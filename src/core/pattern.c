#include "pattern.h"

#include <math.h>
#include <stddef.h>

#include "color.h"
#include "kinds.h"
#include "num.h"
#include "own.h"

#define LAYERED 2, {"bands", "lines"}
#define NO_VARIANTS 0, {0}
#define NO_MARKS 0, {0}
#define USUAL_COUNTS {3, 8}

const KindInfo KINDS[KIND_COUNT] = {
	[K_TRIANGLES] = {"Triangles", "triangles", F_MESH, STYLE_ABSTRACT, {24, 90}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_SHARDS] = {"Shards", "shards", F_MESH, STYLE_ABSTRACT, {24, 90}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_SPLINTERS] = {"Splinters", "splinters", F_MESH, STYLE_ABSTRACT, {60, 160}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_SQUARES] = {"Squares", "squares", F_MESH, STYLE_ABSTRACT, {24, 90}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_HEXAGONS] = {"Hexagons", "hexagons", F_MESH, STYLE_ABSTRACT, {24, 90}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_STRIPES] = {"Stripes", "stripes", F_MESH, STYLE_ABSTRACT, {24, 90}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_RAYS] = {"Rays", "rays", F_MESH, STYLE_ABSTRACT, {24, 90}, {8, 36}, NO_VARIANTS, NO_MARKS},
	[K_WAVES] = {"Waves", "waves", F_LAYERS, STYLE_ABSTRACT, {40, 140}, USUAL_COUNTS, LAYERED, NO_MARKS},
	[K_PEAKS] = {"Peaks", "peaks", F_LAYERS, STYLE_ABSTRACT, {40, 140}, USUAL_COUNTS, LAYERED, NO_MARKS},
	[K_STEPS] = {"Steps", "steps", F_LAYERS, STYLE_ABSTRACT, {30, 100}, USUAL_COUNTS, LAYERED, NO_MARKS},
	[K_BUBBLES] = {"Bubbles", "bubbles", F_STREWN, STYLE_ABSTRACT, {8, 28}, {20, 140}, NO_VARIANTS,
		6, {M_CIRCLE, M_SQUARE, M_DIAMOND, M_TRIANGLE, M_HEXAGON, M_STAR}},
	[K_RINGS] = {"Rings", "rings", F_LAYERS, STYLE_ABSTRACT, {24, 90}, {4, 14}, NO_VARIANTS,
		5, {M_CIRCLE, M_SQUARE, M_DIAMOND, M_HEXAGON, M_STAR}},
	[K_DOTS] = {"Dots", "dots", F_STREWN, STYLE_ABSTRACT, {12, 36}, USUAL_COUNTS, NO_VARIANTS,
		6, {M_CIRCLE, M_SQUARE, M_DIAMOND, M_HEXAGON, M_STAR, M_CROSS}},
	[K_BLOBS] = {"Blobs", "blobs", F_STREWN, STYLE_ABSTRACT, {50, 140}, {3, 9}, NO_VARIANTS, NO_MARKS},
	[K_WASH] = {"Colour wash", "wash", F_LAYERS, STYLE_ABSTRACT, {50, 120}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_CELLS] = {"Cells", "cells", F_MESH, STYLE_ABSTRACT, {30, 110}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_CUBES] = {"Cubes", "cubes", F_MESH, STYLE_ABSTRACT, {30, 110}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_BRICKS] = {"Bricks", "bricks", F_MESH, STYLE_FABRIC, {16, 60}, USUAL_COUNTS,
		3, {"running", "stacked", "basket"}, NO_MARKS},
	[K_HERRINGBONE] = {"Herringbone", "herringbone", F_MESH, STYLE_FABRIC, {14, 50}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_CHEVRONS] = {"Chevrons", "chevrons", F_MESH, STYLE_FABRIC, {20, 80}, {4, 16},
		3, {"up", "down", "classic"}, NO_MARKS},
	[K_QUILT] = {"Quilt", "quilt", F_MESH, STYLE_FABRIC, {30, 100}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_PENROSE] = {"Penrose", "penrose", F_MESH, STYLE_ABSTRACT, {24, 80}, USUAL_COUNTS, NO_VARIANTS, NO_MARKS},
	[K_PLAID] = {"Plaid", "plaid", F_LAYERS, STYLE_FABRIC, {16, 70}, USUAL_COUNTS, 2, {"gingham", "tartan"}, NO_MARKS},
	[K_SCALES] = {"Scales", "scales", F_LAYERS, STYLE_FABRIC, {24, 80}, {2, 5}, 2, {"rings", "flat"}, NO_MARKS},
	[K_ARCHES] = {"Arches", "arches", F_LAYERS, STYLE_FABRIC, {50, 160}, {2, 6},
		3, {"corners", "rainbows", "rings"}, NO_MARKS},
	[K_CONFETTI] = {"Confetti", "confetti", F_STREWN, STYLE_ABSTRACT, {10, 32}, {40, 260}, NO_VARIANTS,
		7, {M_MIXED, M_STRIP, M_CIRCLE, M_SQUARE, M_TRIANGLE, M_STAR, M_CROSS}},
	[K_CONTOURS] = {"Contours", "contours", F_LINES, STYLE_ABSTRACT, {40, 160}, {8, 24},
		3, {"lines", "bands", "map"}, NO_MARKS},
	[K_TRUCHET] = {"Truchet", "truchet", F_LINES, STYLE_ABSTRACT, {20, 70}, USUAL_COUNTS,
		3, {"arcs", "lines", "triangles"}, NO_MARKS},
	[K_FLOW] = {"Flow", "flow", F_LINES, STYLE_ABSTRACT, {10, 36}, USUAL_COUNTS, 2, {"even", "tapered"}, NO_MARKS},
	[K_HEATMAP] = {"Heat map", "heatmap", F_LINES, STYLE_GRAPHIC, {16, 70}, {3, 9}, 4, {"trails", "arcs", "orbits", "streets"},
		3, {M_CIRCLE, M_SQUARE, M_STRIP}, .since = 14},
	[K_DITHER] = {"Dither", "dither", F_STREWN, STYLE_GRAPHIC, {6, 16}, {2, 7},
		9, {"clouds", "orbs", "balls", "ripples", "spiral", "marble", "ridges", "waves", "sweep"},
		8, {M_SQUARE, M_CIRCLE, M_DIAMOND, M_CROSS, M_RING, M_DASH, M_SPLIT, M_HALF}, .since = 14},
	[K_INDUSTRIAL] = {"Nu Industrial", "nuIndustrial", F_STREWN, STYLE_GRAPHIC, {70, 150}, USUAL_COUNTS,
		5, {"sheet", "poster", "panels", "icons", "tape"}, NO_MARKS, .since = 16},
	[K_SASHIKO] = {"Sashiko", "sashiko", F_LINES, STYLE_FABRIC, {90, 180}, USUAL_COUNTS, 14, {"hemp", "circles", "waves", "tortoiseshell",
		"nested", "feathers", "persimmon", "steps", "mountains", "net", "squares", "crosses", "fence", "rice"}, NO_MARKS, .since = 17},
	[K_RIDGELINES] = {"Ridgelines", "ridgelines", F_LINES, STYLE_ABSTRACT, {90, 260}, {18, 70},
		7, {"massif", "range", "islands", "dunes", "crater", "valley", "waves"}, NO_MARKS, .since = 17},
	[K_WEAVE] = {"Weave", "weave", F_LAYERS, STYLE_FABRIC, {12, 116}, USUAL_COUNTS,
		9, {"twill", "plain", "herringbone", "diamond", "satin", "basket", "cane", "hexagonal", "own"}, NO_MARKS, .since = 17},
	[K_ONE_LINE] = {"One line", "oneLine", F_LINES, STYLE_ABSTRACT, {16, 60}, {2, 9},
		5, {"folded", "wander", "switchback", "keys", "spiral"}, NO_MARKS, .since = 17},
	[K_OP_ART] = {"Op art", "opArt", F_LAYERS, STYLE_GRAPHIC, {28, 60}, USUAL_COUNTS,
		5, {"checks", "stripes", "dots", "cubes", "tunnel"}, NO_MARKS, .since = 17},
	[K_CITY] = {"Isometric city", "isometricCity", F_LAYERS, STYLE_SCENES, {44, 120}, USUAL_COUNTS,
		3, {"metropolis", "blocks", "oldTown"}, NO_MARKS, .since = 17},
	[K_PIXEL_LAND] = {"Pixel land", "pixelLand", F_LAYERS, STYLE_SCENES, {3, 8}, {2, 4},
		7, {"lake", "islands", "desert", "forest", "city", "alpine", "shore"}, NO_MARKS, .since = 17},
	[K_GUILLOCHE] = {"Guilloche", "guilloche", F_LINES, STYLE_ABSTRACT, {6, 9}, USUAL_COUNTS,
		8, {"banknote", "medallion", "certificate", "dial", "waves", "lace", "friezes", "corona"}, NO_MARKS, .since = 17},
	[K_ENGRAVING] = {"Engraving", "engraving", F_LINES, STYLE_GRAPHIC, {7, 11}, USUAL_COUNTS,
		7, {"spheres", "drapery", "shells", "knots", "rings", "clouds", "sea"}, NO_MARKS, .since = 17},
	[K_BOTANICAL] = {"Botanical", "botanical", F_STREWN, STYLE_SCENES, {110, 210}, USUAL_COUNTS,
		8, {"trailing", "foliage", "climbing", "scattered", "meadow", "wreath", "border", "pressed"}, NO_MARKS, .since = 17},
	[K_SPECTROGRAM] = {"Spectrogram", "spectrogram", F_LINES, STYLE_GRAPHIC, {3, 5}, USUAL_COUNTS,
		6, {"voice", "birdsong", "whale", "drums", "strings", "radio"}, NO_MARKS, .since = 17},
	[K_SCANLINES] = {"Scanlines", "scanlines", F_STREWN, STYLE_GRAPHIC, {70, 130}, USUAL_COUNTS,
		6, {"closeup", "dots", "wireframe", "slot", "rolling", "torn"}, NO_MARKS, .since = 17},
	[K_GROWTH] = {"Growth", "growth", F_LAYERS, STYLE_ABSTRACT, {4, 8}, USUAL_COUNTS,
		6, {"mixed", "falling", "drifting", "slanted", "terraces", "misty"}, NO_MARKS, .since = 18},
	[K_SPLIT_COLOR] = {"Split colour", "splitColor", F_LINES, STYLE_GRAPHIC, {12, 24}, USUAL_COUNTS,
		5, {"scribble", "hatching", "zigzag", "loops", "mesh"}, NO_MARKS, .since = 18},
	[K_LIGHT_BARS] = {"Light bars", "lightBars", F_STREWN, STYLE_ABSTRACT, {40, 40}, {14, 34},
		6, {"side", "fan", "bloom", "nested", "wave", "spiral"}, NO_MARKS, .since = 18},
	[K_GLASS_LIGHTS] = {"Glass lights", "glassLights", F_STREWN, STYLE_ABSTRACT, {40, 40}, {3, 8},
		6, {"loose", "horizon", "planet", "nested", "froth", "string"}, NO_MARKS, .since = 18},
	[K_ASCII] = {"ASCII", "ascii", F_STREWN, STYLE_GRAPHIC, {12, 20}, {1, 1}, 17, {"planet", "fire", "rain", "donut", "links", "cube", "gem", "sea",
		"tunnel", "clouds", "galaxy", "lava", "mountains", "heart", "eye", "ripples", "head"}, NO_MARKS, .since = 18},
	[K_READOUTS] = {"Readouts", "readouts", F_STREWN, STYLE_GRAPHIC, {40, 40}, {6, 6}, 4, {"sheet", "single", "strip", "board"}, NO_MARKS, .since = 18},
	[K_FIGURES] = {"Figures", "figures", F_STREWN, STYLE_GRAPHIC, {40, 40}, {1, 1}, 14, {"rosette", "rings", "nested", "blocks", "dots", "pleats", "orb", "knot",
		"whorl", "burst", "stack", "slats", "moire", "emblem"}, NO_MARKS, .since = 18},
	[K_TURING] = {"Turing", "turing", F_LAYERS, STYLE_ABSTRACT, {12, 40}, USUAL_COUNTS, 12, {"maze", "spots", "holes", "stripes", "fingerprint", "rosettes",
		"circuit", "honey", "rings", "fade", "ridges", "scales"}, NO_MARKS, .since = 18},
	[K_CIRCUIT] = {"Circuit board", "circuitBoard", F_LINES, STYLE_GRAPHIC, {16, 38}, {1, 7}, 12, {"board", "processor", "round", "modules", "traces", "bus",
		"ribbon", "vortex", "windings", "streets", "honey", "calm"}, NO_MARKS, .since = 18},
	[K_CORAL] = {"Coral", "coral", F_STREWN, STYLE_ABSTRACT, {14, 34}, {3, 9}, 13, {"coral", "brain", "colony", "snowflake", "polyps", "ages", "ring",
		"heart", "reef", "ripples", "frame", "beads", "small"}, NO_MARKS, .since = 18},
	[K_MAP] = {"Map", "map", F_STREWN, STYLE_GRAPHIC, {80, 130}, {14, 30}, 16, {"hiking", "military", "flight", "sea", "orienteering", "atlas", "geology", "ski",
		"oldWorld", "weather", "survey", "relief", "cutPaper", "laserScan", "recon", "moon"}, NO_MARKS, .since = 18},
	[K_FLUX] = {"Flux", "flux", F_LINES, STYLE_ABSTRACT, {1, 1}, {3, 7}, 15, {"flare", "eclipse", "whirlpool", "curtains", "net", "fountain", "strings", "knot",
		"meeting", "lantern", "broken", "magnet", "halo", "globe", "warp"}, NO_MARKS, .since = 19},
	[K_CARVED] = {"Carved", "carved", F_LAYERS, STYLE_ABSTRACT, {1, 1}, {4, 13}, 13, {"winding", "ribbons", "hills", "canyon", "dunes", "bowl", "ripples",
		"whirl", "islands", "blocks", "crate", "flower", "domes"}, NO_MARKS, .since = 19},
	[K_BLACK_HOLE] = {"Black hole", "blackHole", F_STREWN, STYLE_SCENES, {2, 5}, {1, 1}, 10, {"horizon", "halo", "closeUp", "pair", "swarm", "storm", "jets",
		"torn", "lens", "rings"}, NO_MARKS, .since = 19},
	[K_FOLDED] = {"Folded", "folded", F_LINES, STYLE_ABSTRACT, {5, 16}, {1, 1}, 12, {"screen", "accordion", "rows", "carousel", "scroll", "book", "ribbon",
		"stairs", "tower", "village", "crossing", "maze"}, NO_MARKS, .since = 19},
	[K_WIREFRAME] = {"Wireframe", "wireframe", F_LINES, STYLE_GRAPHIC, {40, 40}, {16, 26}, 17, {"solid", "nested", "swarm", "planet", "ring", "knot", "vase",
		"shell", "land", "ripples", "well", "tunnel", "city", "hypercube", "gyroscope", "spiral", "rows"}, NO_MARKS, .since = 19},
	[K_MARBLING] = {"Marbling", "marbling", F_LAYERS, STYLE_ABSTRACT, {64, 114}, {110, 280}, 18, {"nonpareil", "bouquet", "combed", "feathers", "chevrons", "curls",
		"stones", "rings", "agate", "flames", "waves", "whirl", "hearts", "blooms", "storm", "stirred", "marble", "strata"}, NO_MARKS, .since = 19},
	[K_MID_CENTURY] = {"Mid-century", "midCentury", F_STREWN, STYLE_ABSTRACT, {40, 40}, {3, 5}, 9, {"mix", "arches", "hills", "circles", "leaves", "pebbles",
		"ribbons", "totem", "atomic"}, NO_MARKS, .since = 21},
	[K_PETALS] = {"Petals", "petals", F_STREWN, STYLE_ABSTRACT, {34, 84}, USUAL_COUNTS, 7, {"dahlia", "lotus", "pinecone", "sunflower", "quills", "beads",
		"mosaic"}, NO_MARKS, .since = 21},
	[K_METRO] = {"Metro", "metro", F_LINES, STYLE_GRAPHIC, {44, 84}, {5, 10}, 7, {"interchange", "trunk", "orbital", "corridor", "grid", "sixty", "calm"}, NO_MARKS, .since = 21},
};

const enum Kind KIND_ORDER[KIND_COUNT] = {K_TRIANGLES, K_SHARDS, K_SPLINTERS, K_CELLS, K_SQUARES,
	K_HEXAGONS, K_CUBES, K_BRICKS, K_HERRINGBONE, K_CHEVRONS, K_QUILT, K_PENROSE, K_STRIPES, K_RAYS,
	K_WAVES, K_PEAKS, K_STEPS, K_RINGS, K_PLAID, K_SCALES, K_ARCHES, K_WASH, K_OP_ART, K_CITY, K_WEAVE, K_PIXEL_LAND, K_GROWTH, K_TURING, K_CARVED, K_MARBLING,
	K_BUBBLES, K_DOTS, K_BLOBS, K_CONFETTI, K_DITHER, K_INDUSTRIAL, K_BOTANICAL, K_SCANLINES, K_LIGHT_BARS, K_MID_CENTURY, K_PETALS, K_GLASS_LIGHTS, K_ASCII, K_READOUTS, K_FIGURES, K_CORAL, K_BLACK_HOLE, K_MAP, K_CONTOURS, K_TRUCHET, K_FLOW, K_HEATMAP, K_RIDGELINES,
	K_SASHIKO, K_ONE_LINE, K_GUILLOCHE, K_ENGRAVING, K_SPECTROGRAM, K_SPLIT_COLOR, K_FOLDED, K_CIRCUIT, K_METRO, K_FLUX, K_WIREFRAME};

uint64_t kinds_of_style(enum Style style) {
	uint64_t kinds = 0;
	for (int k = 0; k < KIND_COUNT; k++)
		if (KINDS[k].style == style) kinds |= (uint64_t)1 << k;
	return kinds;
}

const ColorSet SETS[SET_COUNT] = {
	{"Dusk", 4, {0x1d1b4b, 0x7a3cff, 0xff3d81, 0xffc53d}},
	{"Deep sea", 4, {0x04162e, 0x0b4f8a, 0x19b3c4, 0xb8f5e0}},
	{"Ember", 4, {0x1f0a0a, 0x8a1c1c, 0xf25c1f, 0xffd36b}},
	{"Forest", 4, {0x0b1f17, 0x1f6b47, 0x7fc96b, 0xf2f0c4}},
	{"Candy", 4, {0x2b1055, 0xd53f8c, 0xff9ec4, 0xfff1b8}},
	{"Ice", 4, {0x0a1128, 0x274690, 0x8fb8ed, 0xf1f7ff}},
	{"Neon", 4, {0x0a0a14, 0x00e5ff, 0xff2bd6, 0xf9f871}},
	{"Clay", 4, {0x2d1e17, 0xa4553b, 0xe0a76f, 0xf6e7cf}},
	{"Ink", 4, {0x101014, 0x3a3a46, 0x9a9aa8, 0xf2f2f5}},
	{"Orchard", 4, {0x1b2a1f, 0xd1495b, 0xedae49, 0x66a182}},
	{"Plum", 4, {0x1a0b2e, 0x5b2a86, 0xc964cf, 0xffd6f5}},
	{"Paper", 4, {0xf4efe6, 0xd9cbb3, 0x8c7b6b, 0x2e2a26}},
	{"Primary", 4, {0xf2ead8, 0x1f4e9c, 0xe0412b, 0xf2b705}},
	{"Sunset", 4, {0x2a0f3d, 0x9b2f6f, 0xf0745a, 0xffd8a8}},
	{"Print", 4, {0xfbf6ec, 0xff6f91, 0x3d5afe, 0xffd166}},
	{"Rust Belt", 5, {0x190612, 0xdb0608, 0xf5c509, 0x2ae77d, 0x10578a}},
	{"Game Show", 4, {0x141518, 0xb01a33, 0xd21f3c, 0xe5e6e8}},
};
const ColorSet WOODLAND = {"Woodland", 4, {0x3a3240, 0x4e4f30, 0x7d7d2f, 0xa0977b}};

static Rgba of_hex(uint32_t hex) {
	return (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255};
}

static int pick(Rng *rng, int count) { return (int)(rng_next(rng) * count); }

static double among(Rng *rng, double low, double high) { return low + rng_next(rng) * (high - low); }

static int between(Rng *rng, int low, int high) { return (int)js_round(among(rng, low, high)); }

static double hundredths(double x) { return js_round(x * 100) / 100; }

static double share(Rng *rng, double low, double high) { return hundredths(among(rng, low, high)); }

static void take_colors(Pattern *p, const ColorSet *set, bool reversed, bool fewer) {
	for (int i = 0; i < set->count; i++) {
		/* Fewer is one gone after the first, so the base stays. */
		if (fewer && i == 1) continue;
		p->colors[p->color_count++] = of_hex(set->colors[reversed ? set->count - 1 - i : i]);
	}
}

bool pattern_is_lines(const Pattern *p) {
	switch (p->kind) {
	case K_FLOW: case K_HEATMAP: case K_SASHIKO: case K_RIDGELINES: case K_ONE_LINE: case K_GUILLOCHE: case K_SPLIT_COLOR: return true;
	case K_TRUCHET: return p->variant != V_HALVES;
	case K_CONTOURS: return p->variant == V_CONTOUR_LINES;
	case K_WAVES: case K_PEAKS: case K_STEPS: return p->variant == V_LINES;
	default: return false;
	}
}

bool pattern_takes_outlines(const Pattern *p) {
	return KINDS[p->kind].family != F_MESH && p->kind != K_WASH && p->kind != K_DITHER && p->kind != K_INDUSTRIAL &&
		p->kind != K_WEAVE && p->kind != K_OP_ART && p->kind != K_PIXEL_LAND && p->kind != K_ENGRAVING &&
		p->kind != K_SPECTROGRAM && p->kind != K_SCANLINES && p->kind != K_GROWTH && (p->kind < K_FLUX || p->kind == K_MID_CENTURY) && !pattern_is_lines(p);
}

const char *pattern_linjal_variant(const Pattern *p, bool *lines) {
	const KindInfo *kind = &KINDS[p->kind];
	*lines = p->has_lines;
	if (!kind->variant_count) return "";
	if (p->kind == K_CONTOURS && p->variant == V_CONTOUR_MAP && !p->has_lines) {
		*lines = true;
		return "bands";
	}
	if (p->kind == K_CONTOURS && p->variant == V_CONTOUR_BANDS && p->has_lines) return "outlined";
	return kind->variants[p->variant];
}

/* When a seed was thrown: the last Skifte that gave what it then did, 13 for 1.3. */
enum Age { AGE_V1 = 10, AGE_V13 = 13, AGE_V14 = 14, AGE_V15 = 15, AGE_V16 = 16, AGE_V17 = 17, AGE_V18 = 18, AGE_V20 = 20, AGE_NOW = 21 };

/* A family first, then a kind in it, so the many tilings don't crowd out the few kinds of lines. */
static enum Kind pick_kind(Rng *rng, enum Age age) {
	enum Family family = (enum Family)pick(rng, FAMILY_COUNT);
	enum Kind there[KIND_COUNT];
	int count = 0;
	for (int i = 0; i < KIND_COUNT; i++)
		if (KINDS[KIND_ORDER[i]].family == family && KINDS[KIND_ORDER[i]].since <= (int)age) there[count++] = KIND_ORDER[i];
	return there[pick(rng, count)];
}

static Pattern throw_all(uint32_t seed, const enum Kind *wanted, enum Age age, bool in_set) {
	/* The draws are in Linjal's order: each one moves the next along. */
	Rng rng = rng_make((double)seed * 2654435761.0 + 17);
	Pattern p = {.finish = USUAL_FINISH, .swell_scale = 1, .sorts_shards = age < AGE_V15};
	bool v1 = age == AGE_V1;
	p.kind = pick_kind(&rng, age);
	if (wanted) p.kind = *wanted;
	const KindInfo *kind = &KINDS[p.kind];
	p.set = pick(&rng, SET_COUNT);
	bool reversed = rng_next(&rng) < 0.25;
	bool fewer = rng_next(&rng) < 0.25 && SETS[p.set].count > 3;
	take_colors(&p, &SETS[p.set], reversed, fewer);
	bool classic = v1 && p.kind == K_CHEVRONS;
	if (classic) p.variant = V_CLASSIC;
	else if (p.kind == K_CHEVRONS) p.variant = pick(&rng, V_CLASSIC);
	else if (kind->variant_count) p.variant = pick(&rng, kind->variant_count);
	bool lines = pattern_is_lines(&p);
	/* Bands drawn as lines alone want many more of them. */
	Span counts = lines && kind->family == F_LAYERS ? (Span){12, 30} :
		classic ? (Span)USUAL_COUNTS : kind->counts;
	p.size = between(&rng, kind->sizes.low, kind->sizes.high);
	if (kind->family == F_MESH) p.has_lines = rng_next(&rng) < 0.35;
	else p.has_lines = pattern_takes_outlines(&p) && rng_next(&rng) < 0.12;
	p.stray = share(&rng, 0, 1);
	p.count = between(&rng, counts.low, counts.high);
	p.height = share(&rng, 0.2, 0.9);
	p.angle = between(&rng, -12, 12) * 15;
	p.coloring = (const enum Coloring[]){C_GRADIENT, C_GRADIENT, C_PALETTE, C_TILED, C_FACETS}[pick(&rng, 5)];
	p.shape = (const enum Shape[]){G_LINEAR, G_LINEAR, G_RADIAL, G_CONIC, G_SPIRAL}[pick(&rng, 5)];
	/* Where size is how far apart its lines are, they're as heavy as that allows. */
	if (p.kind == K_TRUCHET || p.kind == K_FLOW)
		p.line_width = fmax(js_round(p.size * share(&rng, 0.06, 0.2) * 2) / 2, 1.5);
	else if (lines) p.line_width = (const double[]){1, 1.5, 2, 2.5, 3}[pick(&rng, 5)];
	else p.line_width = (const double[]){1, 1, 1.5, 2, 3}[pick(&rng, 5)];
	p.line = lines ? (pick(&rng, 5) < 4 ? L_SOLID : L_DASHED) :
		(const enum Line[]){L_SOLID, L_SOLID, L_DASHED, L_DOTTED}[pick(&rng, 4)];
	p.mark = kind->marks[0];
	if (kind->mark_count && rng_next(&rng) >= 0.5) p.mark = kind->marks[pick(&rng, p.kind == K_DITHER && age < AGE_V18 ? 5 : kind->mark_count)];
	p.center_x = p.center_y = 0.5;
	if (rng_next(&rng) < 0.3) {
		p.center_x = share(&rng, 0.15, 0.85);
		p.center_y = share(&rng, 0.15, 0.85);
	}
	if (p.kind == K_RAYS && rng_next(&rng) < 0.45)
		p.twist = js_round((rng_next(&rng) - 0.5) * 30) / 10 + 0.0;
	if ((p.kind == K_ARCHES || p.kind == K_CONTOURS || p.kind == K_DITHER || p.kind == K_INDUSTRIAL || p.kind == K_WEAVE || p.kind == K_BOTANICAL) &&
		rng_next(&rng) < 0.3)
		p.gap = share(&rng, 0.04, 0.25);
	p.seed = (uint32_t)between(&rng, 1, 9999);
	/* Now and then some of the colours take more than the rest. */
	if (!v1 && rng_next(&rng) < 0.25) p.share_count = p.color_count;
	for (int i = 0; i < p.share_count; i++)
		p.shares[i] = (const uint8_t[]){1, 1, 1, 3, 5}[pick(&rng, 5)];
	own_throw(&p, &rng, in_set);
	return p;
}

Pattern pattern_random(uint32_t seed) { return throw_all(seed, NULL, AGE_NOW, false); }

Pattern pattern_random_of(uint32_t seed, enum Kind kind) { return throw_all(seed, &kind, AGE_NOW, false); }

Pattern pattern_random_v20(uint32_t seed, const enum Kind *kind) { return throw_all(seed, kind, AGE_V20, false); }

Pattern pattern_random_v18(uint32_t seed, const enum Kind *kind) { return throw_all(seed, kind, AGE_V18, false); }

Pattern pattern_random_v17(uint32_t seed, const enum Kind *kind) { return throw_all(seed, kind, AGE_V17, false); }

Pattern pattern_random_v16(uint32_t seed, const enum Kind *kind) { return throw_all(seed, kind, AGE_V16, false); }

Pattern pattern_random_v15(uint32_t seed, const enum Kind *kind) { return throw_all(seed, kind, AGE_V15, false); }

Pattern pattern_random_v14(uint32_t seed, const enum Kind *kind) { return throw_all(seed, kind, AGE_V14, false); }

Pattern pattern_random_v1(uint32_t seed, const enum Kind *kind) { return throw_all(seed, kind, AGE_V1, false); }

Pattern pattern_random_v13(uint32_t seed, const enum Kind *kind) { return throw_all(seed, kind, AGE_V13, false); }

double pattern_share(const Pattern *p, int color) {
	if (!p->share_count) return 1.0 / p->color_count;
	int whole = 0;
	for (int i = 0; i < p->share_count; i++) whole += p->shares[i];
	return whole ? (double)p->shares[color] / whole : 1.0 / p->color_count;
}

/* The sets there were, in the order they were in. */
static int old_set(int number) { return number == 0 ? 0 : number == 1 ? SET_RETIRED : number - 1; }

Pattern pattern_random_old(uint32_t seed) {
	Rng rng = rng_make((double)seed * 2654435761.0 + 17);
	Pattern p = {.center_x = 0.5, .center_y = 0.5, .old = true, .sorts_shards = true, .finish = USUAL_FINISH, .swell_scale = 1};
	p.kind = (enum Kind)pick(&rng, OLD_KIND_COUNT);
	const KindInfo *kind = &KINDS[p.kind];
	p.mark = kind->marks[0];
	p.set = old_set(pick(&rng, OLD_SET_COUNT));
	bool reversed = rng_next(&rng) < 0.25;
	bool fewer = rng_next(&rng) < 0.25;
	take_colors(&p, p.set == SET_RETIRED ? &WOODLAND : &SETS[p.set], reversed, fewer);
	/* Only a mesh had lines, and only for a mesh was this drawn. */
	p.has_lines = kind->family == F_MESH && rng_next(&rng) < 0.35;
	p.size = between(&rng, kind->sizes.low, kind->sizes.high);
	p.stray = hundredths(rng_next(&rng));
	p.count = between(&rng, kind->counts.low, kind->counts.high);
	p.height = hundredths(0.2 + rng_next(&rng) * 0.7);
	p.angle = between(&rng, -12, 12) * 15;
	p.coloring = (const enum Coloring[]){C_GRADIENT, C_GRADIENT, C_PALETTE, C_FACETS}[pick(&rng, 4)];
	p.shape = (const enum Shape[]){G_LINEAR, G_LINEAR, G_RADIAL, G_CONIC, G_SPIRAL}[pick(&rng, 5)];
	p.line_width = (const double[]){1, 1, 1.5, 2, 3}[pick(&rng, 5)];
	p.line = (const enum Line[]){L_SOLID, L_SOLID, L_DASHED, L_DOTTED}[pick(&rng, 4)];
	p.seed = (uint32_t)between(&rng, 1, 9999);
	return p;
}

Pattern pattern_of(uint64_t seed) {
	seed &= ((uint64_t)1 << 48) - 1; /* what's above is for the settings */
	if (seed < SEED_V20) return pattern_random((uint32_t)seed);
	if (seed < SEED_V18) return pattern_random_v20((uint32_t)seed, NULL);
	if (seed < SEED_V17) return pattern_random_v18((uint32_t)seed, NULL);
	if (seed < SEED_V16) return pattern_random_v17((uint32_t)seed, NULL);
	if (seed < SEED_V15) return pattern_random_v16((uint32_t)seed, NULL);
	if (seed < SEED_V14) return pattern_random_v15((uint32_t)seed, NULL);
	if (seed < SEED_V13) return pattern_random_v14((uint32_t)seed, NULL);
	if (seed < SEED_V1) return pattern_random_v13((uint32_t)seed, NULL);
	if (seed < SEED_FIRST) return pattern_random_v1((uint32_t)seed, NULL);
	Pattern p = pattern_random_old((uint32_t)seed);
	/* Dots took no notice of it, and grew as they now do by half. */
	if (p.kind == K_DOTS) p.height = 0.5;
	return p;
}

enum Kind pattern_kind_of(uint64_t seed) {
	static const struct { uint64_t below; enum Age age; } AGES[] = {{SEED_V20, AGE_NOW}, {SEED_V18, AGE_V20}, {SEED_V17, AGE_V18}, {SEED_V16, AGE_V17}, {SEED_V15, AGE_V16}, {SEED_V14, AGE_V15},
		{SEED_V13, AGE_V14}, {SEED_V1, AGE_V13}, {SEED_FIRST, AGE_V1}};
	seed &= ((uint64_t)1 << 48) - 1;
	Rng rng = rng_make((double)(uint32_t)seed * 2654435761.0 + 17);
	for (int i = 0; i < 9; i++)
		if (seed < AGES[i].below) return pick_kind(&rng, AGES[i].age);
	return (enum Kind)pick(&rng, OLD_KIND_COUNT);
}

Pattern pattern_in_set(uint64_t seed) {
	Pattern p = pattern_of(seed);
	/* Only what's thrown now, or was in 1.6 to 2.0, can have others. */
	const uint64_t of = seed & (((uint64_t)1 << 48) - 1);
	enum Age age = of < SEED_V20 ? AGE_NOW : of < SEED_V18 ? AGE_V20 : of < SEED_V17 ? AGE_V18 : of < SEED_V16 ? AGE_V17 : AGE_V16;
	return p.set == SET_ITS_OWN ? throw_all((uint32_t)seed, NULL, age, true) : p;
}

void pattern_made_up_colors(uint32_t seed, Rgba out[4]) {
	Rng rng = rng_make((double)seed * 40503 + 7);
	double hue = rng_next(&rng) * 360;
	/* Small steps keep to one family of colour; a large one reaches across the wheel. */
	double step = rng_next(&rng) < 0.6 ? 20 + rng_next(&rng) * 35 : 70 + rng_next(&rng) * 60;
	if (rng_next(&rng) >= 0.5) step = -step;
	const double looks[4][4] = {/* saturation from, over; value from, over */
		{0.7, 0.25, 0.16, 0.12}, {0.7, 0.25, 0.55, 0.25}, {0.6, 0.35, 0.9, 0.1}, {0.15, 0.3, 0.96, 0.04}};
	for (int i = 0; i < 4; i++) {
		double s = looks[i][0] + rng_next(&rng) * looks[i][1];
		double v = looks[i][2] + rng_next(&rng) * looks[i][3];
		out[i] = color_hsv(hue + step * i, s, v);
	}
}
