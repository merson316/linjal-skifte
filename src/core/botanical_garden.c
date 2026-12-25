#include <string.h>

#include "botanical_parts.h"
#include "own.h"

/* Botanical's plants, grown: Linjal's patternPlants.ts. A style lays its main stems (botanical_styles.c), each sends out what
 * its composition is made of, leaves sit along all of them, and then the widest bare place left gets a twig from the nearest
 * stem, again and again, until it's as full as asked. */

enum { MOST_THINGS = 3600, MOST_TRIES = 900, MOST_LAYERS = 96 };

/* The golden share: steps of it round a whole never come near where they've been. */
#define GOLDEN 0.6180339887
/* The least a leaf stands out from its stem: any less and it would lie along it. */
#define LEAST_STAND 0.36
/* How near things in a layer may be to each other before they're drawn apart, as a share of a leaf. */
#define APART 0.2

double thrown(Growing *g) { return rng_next(g->rng); }

/* A shadow is of leaves alone. */
int list_count(const Growing *g, const PlantSpecies *species, int list) {
	return g->what->is_shadow && list != ON_LEAVES ? 0 : species->counts[list];
}

/* One of a list by how often each comes up, each `size` large with its share at the first of them: none as often as their
 * shares leave over a whole, if there may be none. */
static int dealt(const double *share, size_t size, int count, double roll, bool or_none) {
	double whole = 0;
	for (int i = 0; i < count; i++) whole += *(const double *)((const char *)share + (size_t)i * size);
	double left = roll * (or_none ? fmax(whole, 1) : whole);
	for (int i = 0; i < count; i++) {
		left -= *(const double *)((const char *)share + (size_t)i * size);
		if (left < 0) return i;
	}
	return or_none ? -1 : count - 1;
}

static const PlantLeaf *dealt_leaf(const PlantSpecies *species, double roll) {
	return &species->leaves[dealt(&species->leaves[0].own[LEAF_SHARE], sizeof(PlantLeaf), species->counts[ON_LEAVES], roll, false)];
}

static const PlantTendrils *dealt_tendrils(const Growing *g, const PlantSpecies *species, double roll) {
	const int i = dealt(&species->tendrils[0].own[TENDRIL_SHARE], sizeof(PlantTendrils), list_count(g, species, ON_TENDRILS), roll, true);
	return i < 0 ? NULL : &species->tendrils[i];
}

/* The rounds a leaf stands in: a little slimmer than it is to press with, and all of it to cover. */
static int rounds_of_leaf(const Rib *rib, const double *leaf, Round *rounds) {
	const double half = fmax(rib->length * leaf[LEAF_WIDTH] * 0.5, 1);
	if (leaf[LEAF_FORM] == LEAF_PALM) {
		rounds[0] = (Round){rib_at(rib, 0.42), rib->length * 0.42, rib->length * 0.8};
		return 1;
	}
	const Widths widths = widths_of(leaf[LEAF_BELLY], leaf[LEAF_TIP]);
	const int count = (int)clamp(js_round(rib->length / (half * 1.7)), 3, MOST_ROUNDS);
	const double from = 0.1, to = 0.94, between = rib->length * (to - from) / (count - 1) / 2;
	for (int i = 0; i < count; i++) {
		const double t = lerp(from, to, (double)i / (count - 1));
		/* Lobes and leaflets lean forward, so they reach on past how wide it is there. */
		const double wide = half * fmax(width_at_share(&widths, t), leaf[LEAF_FORM] == LEAF_BLADE ? 0.1 : 0.4);
		rounds[i] = (Round){rib_at(rib, t), fmax(wide * 0.9, rib->length * 0.012), hypot(wide, between) * 1.05};
	}
	return count;
}

/* The room a flower takes: a round where it's seen to be, or several up a spike. */
static int rounds_of_flower(int form, const FlowerLook *look, Vec at, double heading, double radius, Round *rounds) {
	static const double SPIKE[] = {0.1, 0.75, 1.4, 1.95};
	double on = 0.35, r = 0.86;
	const int count = form == FLOWER_SPIKE ? 4 : 1;
	if (form != FLOWER_SPIKE && form != FLOWER_UMBEL) look_room(look, &on, &r);
	for (int i = 0; i < count; i++) {
		if (form == FLOWER_SPIKE) on = SPIKE[i], r = 0.42 - i * 0.07;
		rounds[i] = (Round){{at.x + cos(heading) * radius * on, at.y + sin(heading) * radius * on}, radius * r, 0};
	}
	return count;
}

Stem *planted(Growing *g, Stem stem) {
	Garden *garden = g->garden;
	Stem *kept = arena_alloc(g->arena, sizeof *kept);
	*kept = stem;
	garden->stems = room_for(g->arena, garden->stems, garden->stem_count, &garden->stem_room, sizeof *garden->stems);
	kept->number = garden->stem_count;
	garden->stems[garden->stem_count++] = kept;
	for (int i = stem.parent != NULL; i < stem.spots.n; i++) room_add(g->room, (Round){stem.spots.v[i], fmax(stem.width / 2, 0.5), 0}, -garden->stem_count, i);
	return kept;
}

/* Whether rounds press no harder than so on what's there, as a share of the smaller of two: 1 is wholly over it. What sits
 * on a stem may touch it and the one that grows from. */
static bool fits(const Growing *g, const Round *rounds, int count, const Stem *stem, double most) {
	const int own = stem ? -1 - stem->number : 0, under = stem && stem->parent ? -1 - stem->parent->number : 0;
	for (int i = 0; i < count; i++) {
		const double r = rounds[i].r;
		Near near = room_near(g->room, rounds[i].at, r);
		double off;
		for (const Stood *stood; (stood = near_next(&near, &off));) {
			if (off >= r) continue;
			if (stood->owner < 0 ? stood->owner != own && stood->owner != under && (r - off) / (r + stood->r) * 0.42 > most :
				(r - off) / (2 * fmin(r, stood->r)) > most)
				return false;
		}
	}
	return true;
}

/* Which band something is drawn in, those above over those below; some leaves lie behind the stems. */
int band_of(const Thing *thing) {
	return thing->sort == ON_LEAVES ? thing->is_behind ? 0 : 3 : thing->sort == ON_TENDRILS ? 2 : thing->sort == ON_BERRIES ? 4 : 5;
}

/* The lowest number that none of those has, of what's in its own band and within so much of it. A few do for a whole picture. */
static int lowest_free(const Growing *g, const Thing *thing, int index, double pad, const int *sets) {
	bool taken[MOST_LAYERS] = {false};
	const Garden *garden = g->garden;
	for (int i = 0; i < thing->round_count; i++) {
		const Round *round = &thing->rounds[i];
		const double cover = round->cover > 0 ? round->cover : round->r;
		Near near = room_near(g->room, round->at, cover + pad);
		double off;
		for (const Stood *stood; (stood = near_next(&near, &off));) {
			if (stood->owner < 0 || stood->owner >= index || off + stood->r >= cover + stood->cover + pad) continue;
			const Thing *other = &garden->things[stood->owner];
			if (band_of(other) == band_of(thing) && (!sets || other->layer == thing->layer)) taken[sets ? sets[stood->owner] : other->layer] = true;
		}
	}
	int free = 0;
	while (free < MOST_LAYERS - 1 && taken[free]) free++;
	return free;
}

/* Adds something to the garden, over whatever of its own band it lies on. */
static void added(Growing *g, Thing thing) {
	Garden *garden = g->garden;
	const int number = garden->thing_count;
	thing.layer = lowest_free(g, &thing, number, 0, NULL);
	garden->things = room_for(g->arena, garden->things, number, &garden->thing_room, sizeof *garden->things);
	garden->things[garden->thing_count++] = thing;
	for (int i = 0; i < thing.round_count; i++) room_add(g->room, thing.rounds[i], number, i);
}

/* How one happens to lie, by its own throw: as many as its fold says aren't flat. */
static int lie_of(const double *leaf, double roll) {
	const int form = (int)leaf[LEAF_FORM];
	if (roll >= leaf[LEAF_FOLD] || form == LEAF_PALM) return LIES_FLAT;
	const double share = roll / leaf[LEAF_FOLD];
	if (form == LEAF_FROND) return share < 0.4 ? LIES_CURLED : LIES_FLAT;
	return share < 0.4 ? LIES_ON_EDGE : share < 0.66 ? LIES_CURLED : form == LEAF_BLADE && leaf[LEAF_TEETH] <= 0.02 ? LIES_FOLDED : LIES_FLAT;
}

/* It bends back across its own stem, over it or behind it. */
enum { CROSSES_NOT, CROSSES_OVER, CROSSES_BEHIND };
typedef struct {
	const PlantLeaf *leaf;
	int side;
	double stand; /* how far it stands out from the stem: 0 for one at its end */
	double length, least;
	int crosses;
} LeafAsked;

/* A leaf at a spot of a stem, as large as there's room for; none where there isn't. */
static void add_leaf(Growing *g, const Stem *stem, int spot, LeafAsked asked) {
	static const double SIZES[] = {1, 0.86, 0.72, 0.6, 0.48}, TURNS[] = {0, 0.22, -0.2, 0.42};
	const double *leaf = asked.leaf->own, stray = g->what->p->stray, press = g->what->overlap * g->lushness * 0.75;
	Thing thing = {.sort = ON_LEAVES, .stem = stem, .spot = spot, .own = leaf, .side = asked.side, .is_behind = asked.crosses == CROSSES_BEHIND};
	double *throws = thing.throws;
	for (int i = 0; i < 6; i++) throws[i] = thrown(g);
	const double way = way_along(stem->spots, spot), wanted = asked.length * (1 + (throws[0] - 0.5) * 0.6 * stray), off = (throws[1] - 0.5) * 0.5 * stray;
	const bool is_end = asked.stand == 0;
	const Vec at = stem->spots.v[spot];
	thing.lie = lie_of(leaf, throws[4]);
	const double curled = thing.lie == LIES_CURLED ? lerp(1.9, 2.7, throws[5]) : 1;
	for (int size = 0; size < 5 && SIZES[size] >= asked.least; size++) {
		for (int turn = 0; turn < (is_end || asked.crosses ? 1 : 4); turn++) {
			const double standing = is_end ? 0 : fmax(asked.stand + TURNS[turn] + asked.side * off, LEAST_STAND);
			const double heading = way + asked.side * standing + (is_end ? off : 0), length = wanted * SIZES[size];
			/* Clear of the stem by the rim of ground round it, however far it stands out. */
			const double clear = stem->width * 0.5 + g->unit * 0.024;
			thing.stalk = is_end ? 0 : fmin(clear / fmax(sin(standing), 0.3) + length * 0.03, length * 0.34);
			/* Back towards the way the stem goes as a rule, now and then away from it. */
			const double arch = fmax(leaf[LEAF_ARCH], 0.3 * (curled - 1)) * lerp(0.6, 1.35, fmod(throws[2] * 7, 1)) * curled;
			thing.bend = asked.crosses ? -asked.side * lerp(0.9, 1.3, throws[2]) : throws[2] < 0.18 ? asked.side * arch * 0.6 : -asked.side * arch;
			thing.heading = heading;
			thing.length = length;
			const Rib rib = {{at.x + cos(heading) * thing.stalk, at.y + sin(heading) * thing.stalk}, heading, thing.bend, length};
			thing.round_count = rounds_of_leaf(&rib, leaf, thing.rounds);
			if (fits(g, thing.rounds, thing.round_count, stem, press)) {
				added(g, thing);
				return;
			}
		}
	}
}

/* A tendril at a spot of a stem, if there's room for it to curl. */
static bool add_tendril(Growing *g, const Stem *stem, int spot, const PlantTendrils *tendrils, int side, double stand, double reach) {
	Thing thing = {.sort = ON_TENDRILS, .stem = stem, .spot = spot, .own = tendrils->own, .side = side, .round_count = 3};
	for (int i = 0; i < 4; i++) thing.throws[i] = thrown(g);
	thing.length = reach * fmin(stem->scale, 1) * tendrils->own[TENDRIL_SCALE] * lerp(0.75, 1.1, thing.throws[0]);
	thing.heading = way_along(stem->spots, spot) + side * (stand < 0 ? lerp(0.45, 0.8, thing.throws[1]) : stand);
	Places lines[2];
	tendril_spots(g->arena, stem->spots.v[spot], thing.heading, side, thing.length, tendrils->own[TENDRIL_TURNS], thing.throws, lines);
	for (int i = 0; i < 3; i++)
		thing.rounds[i] = (Round){lines[0].v[(int)js_round((lines[0].n - 1) * (const double[]){0.4, 0.62, 0.86}[i])], thing.length * (const double[]){0.12, 0.2, 0.42}[i], 0};
	if (!fits(g, thing.rounds, 3, stem, 0.24)) return false;
	added(g, thing);
	return true;
}

void with_leaves(Growing *g, Stem *stem, double from, double to) {
	const PlantSpecies *species = stem->species;
	if (!species->counts[ON_LEAVES]) return;
	const double whole = length_of_spots(stem->spots), step = whole / (stem->spots.n - 1);
	int side = thrown(g) < 0.5 ? 1 : -1;
	double along = whole * from;
	/* Along a stem without an end they swell and shrink in slow waves, whole ones all the way. */
	const double swells = fmax(js_round(whole / (g->unit * 4.4)), 1), phase = thrown(g);
	while (along < whole * to && g->garden->thing_count < MOST_THINGS) {
		const PlantLeaf *leaf = dealt_leaf(species, thrown(g));
		const double t = along / whole;
		const int spot = (int)clamp(js_round(along / step + HAIR), 0, stem->spots.n - 1);
		/* A little short at the foot, and shorter and shorter towards the end. */
		const double profile = stem->is_endless ? 0.88 + 0.2 * sin(TAU * (swells * t + phase)) : fmin(0.72 + t * 2, 1) * lerp(1, stem->shrink, pow(t, 1.4));
		const double stand = species->own[SPECIES_ANGLE] * PI / 180 * (stem->is_endless ? 1 : lerp(1.15, 0.62, t));
		const double length = g->unit * stem->scale * leaf->own[LEAF_SCALE] * profile, roll = thrown(g);
		const int crosses = roll < 0.07 ? CROSSES_OVER : roll < 0.16 ? CROSSES_BEHIND : CROSSES_NOT;
		add_leaf(g, stem, spot, (LeafAsked){leaf, side, crosses ? LEAST_STAND : stand, length, 0.45, crosses});
		const PlantTendrils *curl = dealt_tendrils(g, species, thrown(g) * 1.6);
		if (curl && t > 0.1) add_tendril(g, stem, spot, curl, -side, -1, g->unit * 0.42);
		if (species->own[SPECIES_ORDER] != LEAVES_ALTERNATE) add_leaf(g, stem, spot, (LeafAsked){leaf, -side, stand, length, 0.45, CROSSES_NOT});
		if (species->own[SPECIES_ORDER] == LEAVES_WHORLED) add_leaf(g, stem, spot, (LeafAsked){leaf, side, stand * 0.3, length * 0.8, 0.45, CROSSES_NOT});
		side = -side;
		const double apart = g->unit * stem->scale * leaf->own[LEAF_SCALE] * species->own[SPECIES_SPACING] / pow(g->lushness, 0.4);
		along += fmax(fmax(apart, g->unit * 0.05), 3) * lerp(0.72, 1.05, profile);
	}
}

double share_of_spot(const Stem *stem, int spot) {
	const int last = stem->spots.n - 1;
	return (double)(stem->entry && spot != stem->entry + last ? (spot - stem->entry + last) % last : spot) / last;
}

Stem twig_along(const Growing *g, Stem *parent, int spot, Places spots, double scale, double thickness) {
	const int last = parent->spots.n - 1;
	const double time = lerp(parent->from, parent->to, share_of_spot(parent, spot)), wide = fmax(parent->width * thickness, g->unit * 0.014);
	return (Stem){
		.spots = spots, .species = parent->species, .parent = parent, .parent_spot = spot, .scale = scale, .taper = 0.4, .shrink = 0.4,
		/* Never wider than what it grows from is there. */
		.width = fmin(wide, parent->width * lerp(1, parent->taper, (double)spot / last) * 0.9),
		.from = time, .to = time + 0.25 + length_of_spots(spots) / (g->unit * 14),
	};
}

Stem twig_to(const Growing *g, Stem *parent, int spot, Vec to, double pull, double stand, double scale) {
	const Vec at = parent->spots.v[spot];
	const double way = way_along(parent->spots, spot), asked = atan2(to.y - at.y, to.x - at.x), off = atan2(sin(asked - way), cos(asked - way));
	/* It sets out nearly the way the stem goes, then arches over to where it's going. */
	const double heading = way + (off < 0 ? -1 : 1) * fmin(fabs(off), stand);
	return twig_along(g, parent, spot, arched_to(g->arena, at, heading, to, pull, g->unit * 0.11), scale, 0.64);
}

Stem stem_between(const Growing *g, Vec root, Vec tip, double arch, const PlantSpecies *species, double scale, double from) {
	const double way = atan2(tip.y - root.y, tip.x - root.x);
	const Places spots = arched_to(g->arena, root, way - arch * 1.15, tip, 0.55, g->unit * 0.11);
	return (Stem){.spots = spots, .species = species, .width = fmax(g->unit * scale * 0.05 * species->own[SPECIES_THICKNESS], 0.8), .taper = 0.4,
		.shrink = 0.4, .from = from, .to = from + 0.3 + length_of_spots(spots) / (g->unit * 14), .scale = scale};
}

/* A bud on a side stem of its own beside a flower, on whichever side there's room. */
static void with_bud(Growing *g, Stem *stem, Round flower, int side) {
	const int last = stem->spots.n - 1, spot = (int)fmax(js_round(last * 0.62), 1);
	const double heading = way_along(stem->spots, last), size = g->unit * 0.2, far = flower.r + size * 1.5;
	for (int i = 0; i < 2; i++, side = -side) {
		const double way = heading + side * 1.15;
		const Vec to = {flower.at.x + cos(way) * far, flower.at.y + sin(way) * far};
		if (to.y - size * 1.4 <= g->sky || !fits(g, &(Round){to, size, 0}, 1, NULL, 0.1)) continue;
		Stem *twig = planted(g, twig_to(g, stem, spot, to, 0.6, 0.5, stem->scale * 0.6));
		with_end(g, twig, (Ending){.radius = g->unit * 0.4, .blooms = 9, .rank = 1, .is_bud = true});
		with_leaves(g, twig, 0.3, 0.8);
		return;
	}
}

/* What a stem ends in: a flower, berries or a leaf. */
void with_end(Growing *g, Stem *stem, Ending ending) {
	const PlantSpecies *species = stem->species;
	const int spot = stem->spots.n - 1, flowers = list_count(g, species, ON_FLOWERS);
	const double press = ending.press > 0 ? ending.press : 0.12 + g->what->overlap * 0.3;
	Thing thing = {.stem = stem, .spot = spot, .heading = way_along(stem->spots, spot), .side = 1};
	double *throws = thing.throws;
	for (int i = 0; i < MOST_THROWS; i++) throws[i] = thrown(g);
	const Vec at = stem->spots.v[spot];
	/* The first of a plant that flowers is always a flower. */
	const bool blossoms = ending.is_leading && flowers;
	const int bloom = blossoms || throws[11] < ending.blooms ? dealt(&species->flowers[0].own[FLOWER_SHARE], sizeof(PlantFlower), flowers, throws[8], !blossoms) : -1;
	if (bloom >= 0) {
		const PlantFlower *flower = &species->flowers[bloom];
		const int form = (int)flower->own[FLOWER_FORM];
		/* Its view and how far it's open are dealt, not thrown, so no two near each other are alike. */
		throws[1] = fmod(g->opened_from + g->opened * GOLDEN, 1);
		throws[6] = fmod(g->opened_from + g->opened * GOLDEN * 1.7, 1);
		thing.look = flower_look(flower, throws, ending.is_leading);
		if (ending.is_bud && form == FLOWER_OPEN) thing.look.is_bud = true;
		const double open = fmin(g->unit * 0.62 * stem->scale * ending.rank, ending.radius) * flower->own[FLOWER_SCALE];
		const double wanted = thing.look.is_bud ? open * 0.78 : open;
		thing.sort = ON_FLOWERS;
		thing.flower = flower;
		thing.own = flower->own;
		for (int size = 0; size < 4; size++) {
			thing.length = wanted * (const double[]){1, 0.85, 0.7, 0.56}[size];
			thing.round_count = rounds_of_flower(form, &thing.look, at, thing.heading, thing.length, thing.rounds);
			if (!fits(g, thing.rounds, thing.round_count, stem, press)) continue;
			added(g, thing);
			g->opened++;
			if (ending.is_leading && form == FLOWER_OPEN && throws[10] < 0.75) with_bud(g, stem, thing.rounds[0], throws[9] < 0.5 ? 1 : -1);
			return;
		}
	}
	const int berries = dealt(&species->berries[0].own[BERRY_SHARE], sizeof(PlantBerries), list_count(g, species, ON_BERRIES), throws[9], true);
	if (berries >= 0) {
		thing.sort = ON_BERRIES;
		thing.own = species->berries[berries].own;
		thing.length = fmin(g->unit * 0.3 * stem->scale * thing.own[BERRY_SCALE], ending.radius);
		thing.rounds[0] = (Round){at, thing.length, 0};
		thing.round_count = 1;
		if (fits(g, thing.rounds, 1, stem, 0.25)) {
			added(g, thing);
			return;
		}
	}
	if (!species->counts[ON_LEAVES]) return;
	const PlantLeaf *leaf = dealt_leaf(species, throws[10]);
	add_leaf(g, stem, spot, (LeafAsked){leaf, 1, 0, fmin(g->unit * stem->scale * leaf->own[LEAF_SCALE] * 0.7, ending.radius * 1.5), 0.6, CROSSES_NOT});
}

/* The nearest stem a twig can well come from to a bare place, and where along it. */
static Stem *source_for(const Growing *g, Vec at, double reach, int *spot, Vec *to) {
	const double unit = g->unit, most = reach + unit * 2.1;
	double least = INFINITY, off;
	Stem *best = NULL;
	Near near = room_near(g->room, at, most);
	for (const Stood *stood; (stood = near_next(&near, &off));) {
		if (stood->owner >= 0 || off > most) continue;
		Stem *stem = g->garden->stems[-1 - stood->owner];
		/* Not from its very end, where something sits already, nor right at its root. */
		if (!stem->is_endless && (stood->spot < 1 || stood->spot > stem->spots.n - 3)) continue;
		/* The room may hold a copy of the stem: the twig goes to this place from the stem itself. */
		const Vec own = stem->spots.v[stood->spot];
		const Vec there = {at.x + near.by.x - stood->at.x + own.x, at.y + near.by.y - stood->at.y + own.y};
		const double turn = atan2(there.y - own.y, there.x - own.x) - way_along(stem->spots, stood->spot), lean = fabs(atan2(sin(turn), cos(turn)));
		const double cost = (off + unit * 0.2) * (1 + fmax(lean - 1, 0) * 1.1 + fmax(0.35 - lean, 0));
		if (cost < least - HAIR) {
			least = cost;
			best = stem;
			*spot = stood->spot;
			*to = there;
		}
	}
	return best;
}

/* A small cut sprig, or a leaf or flower alone, to fit a bare place. */
static void add_sprig(Growing *g, Vec at, double reach) {
	const Botanical *b = &g->what->p->botanical;
	const PlantSpecies *species = &b->species[dealt(&b->species[0].own[SPECIES_SHARE], sizeof *b->species, b->species_count, thrown(g), false)];
	const double turn = thrown(g), bow = thrown(g), unit = g->unit;
	const double way = g->what->p->angle * PI / 180 + (turn - 0.5) * TAU * g->what->p->stray, far = fmin(reach, unit * 0.9) * (reach > unit * 0.34 ? 0.92 : 0.5);
	const double dx = cos(way) * far, dy = sin(way) * far, scale = clamp(reach / unit * 0.95, 0.12, 0.8), arch = species->own[SPECIES_ARCH] * (bow - 0.5) * 1.6;
	Stem *stem = planted(g, stem_between(g, (Vec){at.x - dx, at.y - dy}, (Vec){at.x + dx * 0.5, at.y + dy * 0.5}, arch, species, scale, 0));
	with_end(g, stem, (Ending){.radius = reach * 0.8, .blooms = 0.75, .rank = 1, .is_bud = reach < unit * 0.4});
	if (reach > unit * 0.3) with_leaves(g, stem, 0.22, 0.82);
}

/* Something from a stem into a bare place: a tendril, a leaf of its own, or a twig with all that has. */
static void grow_into(Growing *g, Vec at, double reach) {
	const double unit = g->unit;
	int spot;
	Vec to;
	Stem *stem = source_for(g, at, reach, &spot, &to);
	if (!stem) return;
	const Vec from = stem->spots.v[spot];
	const double far = distance(to, from), turn = atan2(to.y - from.y, to.x - from.x) - way_along(stem->spots, spot), off = atan2(sin(turn), cos(turn));
	const PlantTendrils *curl = dealt_tendrils(g, stem->species, thrown(g));
	if (curl && reach < unit * 0.62 && add_tendril(g, stem, spot, curl, off < 0 ? -1 : 1, fabs(off) * 0.8, fmax(reach * 0.95, unit * 0.26))) return;
	if (far < unit * 0.55 && reach < unit * 0.4) {
		if (!stem->species->counts[ON_LEAVES]) return;
		const PlantLeaf *leaf = dealt_leaf(stem->species, thrown(g));
		add_leaf(g, stem, spot, (LeafAsked){leaf, off < 0 ? -1 : 1, fmax(fabs(off), 0.02), fmin(far + reach * 0.8, unit * stem->scale * leaf->own[LEAF_SCALE]), 0.4, CROSSES_NOT});
		return;
	}
	Stem *twig = planted(g, twig_to(g, stem, spot, to, 0.55, 0.36, stem->scale * clamp(reach / (unit * 0.62), 0.5, 1)));
	with_end(g, twig, (Ending){.radius = reach * 0.95, .blooms = 0.5, .rank = 1, .is_bud = thrown(g) < 0.4});
	with_leaves(g, twig, 0.18, 0.86);
}

/* Twigs into the widest bare places, the widest first, until none is wider than the fullness leaves. Even the emptiest has
 * something wherever a whole plant would fit, or a large one leaves holes. */
static void fill_bare(Growing *g, bool is_cut) {
	const double fullness = g->what->fullness;
	const double enough = g->unit * (fullness < 0.6 ? 0.8 * pow(0.406 / 0.8, fullness / 0.6) : 1.5 * pow(0.17 / 1.5, fullness));
	for (int tried = 0; tried < MOST_TRIES && g->garden->thing_count < MOST_THINGS; tried++) {
		double reach;
		const Vec at = room_barest(g->room, &reach);
		if (reach < enough) return;
		/* Thrown by the place, so what changes in one corner leaves the others as they were. */
		Rng rng = rng_make(js_round(at.x / g->unit * 900) * 73856093 + js_round(at.y / g->unit * 900) * 19349663 + g->what->seed * 7919), *before = g->rng;
		const int count = g->garden->thing_count;
		g->rng = &rng;
		if (is_cut) add_sprig(g, at, reach);
		else grow_into(g, at, reach);
		g->rng = before;
		/* Whatever grew, the place isn't asked again: at the least it's as wide as it was. */
		room_close(g->room, at, g->garden->thing_count > count ? reach * 0.45 : reach * 0.8);
	}
}

/* How far what a stem ends in reaches past its tip, as a share of a leaf, for the largest it could be. */
double head_of(const Growing *g, const PlantSpecies *species) {
	double most = 0.2;
	for (int i = 0; i < list_count(g, species, ON_FLOWERS); i++) {
		const double *own = species->flowers[i].own;
		most = fmax(most, 0.62 * own[FLOWER_SCALE] * (own[FLOWER_FORM] == FLOWER_SPIKE ? 2.3 : own[FLOWER_FORM] == FLOWER_UMBEL ? 1.3 : 1.05));
	}
	return most;
}

double room_over(const Growing *g, const Stem *stem) {
	return fmax((stem->spots.v[stem->spots.n - 1].y - g->sky) * 0.62 / head_of(g, stem->species), g->unit * 0.3);
}

/* Those that someone put in their place, each by a throw of its own, so one more leaves the rest of the picture as it was. */
static void add_plants(Growing *g) {
	const Planting *what = g->what;
	const Botanical *b = &what->p->botanical;
	for (int i = 0; i < b->plant_count; i++) {
		const PlacedPlant *plant = &b->plants[i];
		const double *own = plant->own, scale = own[PLANT_SCALE];
		Rng rng = rng_make(what->seed * 7919 + own_place(plant->id));
		Growing alone = *g;
		alone.rng = &rng;
		alone.opened = 0;
		alone.opened_from = rng_next(&rng);
		int species = 0;
		for (int k = b->species_count - 1; k >= 0; k--)
			if (strcmp(b->species[k].id, plant->species) == 0) species = k;
		const Vec root = {what->w * own[PLANT_X], what->h * own[PLANT_Y]}, tip = {what->w * own[PLANT_TIP_X], what->h * own[PLANT_TIP_Y]};
		Stem *stem = planted(&alone, stem_between(g, root, tip, own[PLANT_ARCH], &b->species[species], scale, 0));
		/* In a picture with a sky its flower stays in it: no larger than the room over its tip. */
		with_end(&alone, stem, (Ending){.radius = fmin(g->unit * scale, room_over(g, stem)), .blooms = 9, .rank = 1, .is_leading = true});
		with_leaves(&alone, stem, 0.1, 0.9);
	}
}

Garden garden_grow(Arena *arena, const Planting *what, bool sets_apart) {
	const struct PlantStyle *style = &PLANT_STYLES[what->p->variant];
	Garden garden = {0};
	/* What's only needed while it grows. */
	Arena *passing = arena_new();
	Room room;
	Rng rng = rng_make(what->seed * 7919 + 101);
	Growing g = {.what = what, .arena = arena, .garden = &garden, .room = &room, .rng = &rng, .unit = fmin(what->size, fmin(what->w, what->h) * 0.8),
		.lushness = style->lushness, .sky = style->is_whole ? 0 : -INFINITY, .opened_from = fmod(what->seed * 0.377, 1)};
	room = room_make(passing, what->w, what->h, g.unit, style->goes_round, style->allowed, &g);
	if (!what->is_shadow) add_plants(&g);
	style->lay(&g);
	fill_bare(&g, style->is_cut);
	garden.sets = arena_alloc(arena, (size_t)garden.thing_count * sizeof(int) + 1);
	for (int i = 0; sets_apart && i < garden.thing_count; i++) garden.sets[i] = lowest_free(&g, &garden.things[i], i, g.unit * APART, garden.sets);
	arena_free(passing);
	return garden;
}
