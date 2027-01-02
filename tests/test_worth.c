#include "core/worth.h"

#include <stdio.h>

#include "check.h"

static double worth_of(const Settings *s, uint64_t seed) {
	uint64_t used;
	Pattern p = settings_pick(s, seed, &used);
	CHECK(used == seed);
	return pattern_worth(&p, 100, 1920, 1080);
}

static void tells_empty_ones(void) {
	Settings s = settings_default();
	/* Looked at one by one: dither, peaks, waves, steps, contours, flow, heatmap, truchet, blobs that look like a plain colour. */
	const uint32_t empty[] = {2428003935u, 3822527036u, 2439785442u, 555039332u, 1014370274u, 290596127u, 289548133u, 592089959u, 2840093247u};
	for (size_t i = 0; i < sizeof empty / sizeof *empty; i++) CHECK(worth_of(&s, SEED_V15 | empty[i]) < 1);
	/* Fainter than shows from a chair: waves, peaks, flow, steps, confetti, bubbles. */
	const uint32_t faint[] = {31000, 25992, 5417, 26326, 4631, 20337};
	for (size_t i = 0; i < sizeof faint / sizeof *faint; i++) CHECK(worth_of(&s, SEED_V16 | faint[i]) < 1);
	/* And one of each kind that doesn't. */
	const uint32_t full[V15_KIND_COUNT] = {
		2373427596u, 3908715030u, 2641131087u, 102947u, 1402326800u, 2444734903u, 803007565u, 3311988824u,
		642176409u, 91711032u, 3815154637u, 2074251872u, 1767855884u, 613108510u, 4276676070u, 7932u,
		707913242u, 690842164u, 1121413741u, 2885612002u, 842641453u, 910195731u, 71584389u, 3388143684u,
		483076981u, 3574952828u, 2944936502u, 34u, 514968399u, 3714959808u, 469049398u};
	for (int i = 0; i < V15_KIND_COUNT; i++) CHECK(worth_of(&s, SEED_V15 | full[i]) >= 1);
}

static void passes_over_them(void) {
	Settings s = settings_default();
	s.kinds = 1u << K_WAVES; /* where they're most common */
	int before = 0, after = 0;
	for (uint32_t i = 0; i < 150; i++) {
		uint64_t used, again, none = 0;
		Pattern plain = settings_pick_unlike(&s, i * 7919, &none, 0, &used);
		bool empty = pattern_worth(&plain, 100, 1920, 1080) < 1;
		before += empty;
		uint64_t first = used;
		Pattern p = settings_pick_good(&s, i * 7919, &none, 0, 1920, 1080, &used);
		after += pattern_worth(&p, 100, 1920, 1080) < 1;
		/* What's good already is left as it was, and the seed gives the same again. */
		CHECK(empty || pattern_is_odd(&plain) || pattern_is_scarce(&plain) || used == first);
		CHECK(settings_pick(&s, used, &again).seed == p.seed && again == used);
	}
	if (before < 2 || after) printf("empty: %d, then %d\n", before, after);
	CHECK(before >= 2 && after == 0);
}

static void gives_what_there_is(void) {
	/* Nothing but one colour to choose from: it's given all the same. */
	Settings s = settings_default();
	s.sets = 0;
	s.own = 1;
	for (int i = 0; i < 4; i++) s.own_colors[0][i] = 0x204060;
	uint64_t used, none = 0;
	CHECK(settings_pick_good(&s, 5, &none, 0, 1920, 1080, &used).set == SET_OWN);
	for (uint32_t i = 0; i < 12; i++) {
		const Recent recent = {0};
		Pattern made = settings_make(&s, i % 2 ? K_SASHIKO : -1, SET_ITS_OWN, i, &recent, 1080, 2340, &used);
		CHECK(made.set == SET_ITS_OWN && (i % 2 == 0 || made.kind == K_SASHIKO) && seed_set_of(used) == SET_ITS_OWN);
	}
	CHECK(settings_try_good(&s, K_RINGS, 3, 5, 1080, 1920, &used).kind == K_RINGS);
	Pattern p = settings_pick(&s, 5, &used);
	CHECK(pattern_worth(&p, 100, 0, 0) == 1 && pattern_worth(&p, 200, 30000, 10) >= 0);
}

static void goes_with_windows(void) {
	Settings s = settings_default();
	/* As Windows is, and light or dark whichever way it is. */
	const struct { int tone; bool dark_now, dark; } asked[] = {{TONE_MATCH, false, false}, {TONE_MATCH, true, true},
		{TONE_LIGHT, true, false}, {TONE_DARK, false, true}};
	for (int t = 0; t < 4; t++) {
		const bool dark = asked[t].dark;
		s.tone = asked[t].tone;
		s.dark_now = asked[t].dark_now;
		CHECK(settings_wants_dark(&s, s.dark_now) == dark);
		int suited = 0;
		for (uint32_t i = 0; i < 60; i++) {
			uint64_t used, again, none = 0;
			Pattern p = settings_pick_good(&s, i * 7919, &none, 0, 1920, 1080, &used);
			suited += pattern_suits(&p, 100, 1920, 1080, dark) >= 1;
			/* A seed gives the same whichever way Windows is. */
			s.dark_now = !s.dark_now;
			CHECK(settings_pick(&s, used, &again).seed == p.seed && again == used);
			s.dark_now = !s.dark_now;
		}
		if (suited < 60) printf("tone %d: %d of 60\n", s.tone, suited);
		CHECK(suited >= 59);
	}
	/* With nothing but dark colours there's still one where they're to be light. */
	s.tone = TONE_LIGHT;
	s.sets = 0;
	s.own = 1;
	for (int i = 0; i < 4; i++) s.own_colors[0][i] = 0x101010 * (uint32_t)(i + 1);
	uint64_t used, none = 0;
	CHECK(settings_pick_good(&s, 5, &none, 0, 1920, 1080, &used).set == SET_OWN);
	/* It takes no part in trying one out. */
	CHECK(settings_try_good(&s, K_RINGS, 0, 5, 1920, 1080, &used).set == 0);
}

static void passes_over_seams(void) {
	Settings s = settings_default();
	s.kinds = 1u << K_HERRINGBONE | 1u << K_TRIANGLES | 1u << K_RAYS;
	int before = 0, after = 0;
	for (uint32_t i = 0; i < 300; i++) {
		uint64_t used, none = 0;
		Pattern plain = settings_pick_unlike(&s, i * 7919, &none, 0, &used);
		before += pattern_has_seam(&plain);
		Pattern p = settings_pick_good(&s, i * 7919, &none, 0, 1920, 1080, &used);
		after += pattern_has_seam(&p);
		p = settings_try_good(&s, K_HERRINGBONE, 2, i * 7919, 1920, 1080, &used);
		after += pattern_has_seam(&p);
	}
	if (before < 10 || after) printf("seams: %d, then %d\n", before, after);
	CHECK(before >= 10 && after == 0);
	/* Only a sweep of a mesh's colours has one: a spiral goes there and back. */
	Pattern p = pattern_random_of(3, K_HERRINGBONE);
	p.coloring = C_GRADIENT, p.shape = G_CONIC;
	CHECK(pattern_has_seam(&p));
	p.shape = G_SPIRAL;
	CHECK(!pattern_has_seam(&p));
	p.shape = G_CONIC, p.coloring = C_PALETTE;
	CHECK(!pattern_has_seam(&p));
	p = pattern_random_of(3, K_WAVES);
	p.coloring = C_GRADIENT, p.shape = G_CONIC;
	CHECK(!pattern_has_seam(&p));
}

static void passes_over_busy_ones(void) {
	/* Small cells in colours at random look like static: the same cells shaded, or larger, don't. */
	Pattern p = pattern_random_of(3, K_TRIANGLES);
	p.size = 30, p.coloring = C_PALETTE;
	CHECK(pattern_is_busy(&p, 100) && !pattern_is_busy(&p, 200));
	p.coloring = C_TILED;
	CHECK(pattern_is_busy(&p, 100));
	p.coloring = C_GRADIENT;
	CHECK(!pattern_is_busy(&p, 100));
	p.coloring = C_PALETTE, p.size = 80;
	CHECK(!pattern_is_busy(&p, 100) && pattern_is_busy(&p, 50));
	p = pattern_random_of(3, K_PLAID);
	p.size = 16, p.variant = V_GINGHAM;
	CHECK(pattern_is_busy(&p, 100));
	p.variant = V_TARTAN;
	CHECK(!pattern_is_busy(&p, 100));
	/* Glass on paper is grey with a line round every fine ring, and not in the dark or without. */
	p = pattern_random_of(3, K_GLASS_LIGHTS);
	p.has_lines = true, p.colors[0] = (Rgba){0xf6, 0xf2, 0xe8, 0xff};
	CHECK(pattern_is_busy(&p, 100));
	p.has_lines = false;
	CHECK(!pattern_is_busy(&p, 100));
	p.has_lines = true, p.colors[0] = (Rgba){0x07, 0x06, 0x0f, 0xff};
	CHECK(!pattern_is_busy(&p, 100));

	Settings s = settings_default();
	s.kinds = 1u << K_TRIANGLES | 1u << K_CUBES | 1u << K_QUILT | 1u << K_PENROSE;
	int before = 0, after = 0;
	for (uint32_t i = 0; i < 300; i++) {
		uint64_t used, none = 0;
		Pattern plain = settings_pick_unlike(&s, i * 7919, &none, 0, &used);
		before += pattern_is_busy(&plain, 100);
		plain = settings_pick_good(&s, i * 7919, &none, 0, 1920, 1080, &used);
		after += pattern_is_busy(&plain, 100);
		plain = settings_try_good(&s, K_CUBES, 2, i * 7919, 1920, 1080, &used);
		after += pattern_is_busy(&plain, 100);
	}
	if (before < 30 || after) printf("busy: %d, then %d\n", before, after);
	CHECK(before >= 30 && after == 0);
}

/* One line in black and cream, straight and fine, flickers: not with more room, less contrast or round about. */
static void passes_over_flicker(void) {
	Pattern p = pattern_random_of(3, K_ONE_LINE);
	p.variant = V_SWITCHBACK, p.size = 16, p.color_count = 2;
	p.colors[0] = (Rgba){0xf3, 0xee, 0xe2, 0xff}, p.colors[1] = (Rgba){0x12, 0x10, 0x10, 0xff};
	CHECK(pattern_is_busy(&p, 100) && !pattern_is_busy(&p, 200));
	p.variant = V_FOLDED;
	CHECK(!pattern_is_busy(&p, 100));
	p.variant = V_COILED;
	CHECK(pattern_is_busy(&p, 100));
	p.colors[1] = (Rgba){0xd9, 0x30, 0x25, 0xff};
	CHECK(!pattern_is_busy(&p, 100));
	/* So do Op art's stripes, whose size is half the way from one to the next. */
	p = pattern_random_of(3, K_OP_ART);
	p.variant = OP_STRIPES, p.size = 12, p.color_count = 2;
	p.colors[0] = (Rgba){0xf3, 0xee, 0xe2, 0xff}, p.colors[1] = (Rgba){0x12, 0x10, 0x10, 0xff};
	CHECK(pattern_is_busy(&p, 100) && !pattern_is_busy(&p, 150));
	p.variant = OP_DOTS;
	CHECK(!pattern_is_busy(&p, 100));
	Settings s = settings_default();
	for (uint32_t i = 0; i < 200; i++) {
		uint64_t used;
		p = settings_try_good(&s, i % 2 ? K_ONE_LINE : K_OP_ART, -1, i * 7919, 1920, 1080, &used);
		CHECK(!pattern_is_busy(&p, 100));
	}
}

/* What was marked bad by hand far more often than good, of 4,000 looked at: see docs/following-linjal.md. */
static void passes_over_odd_ones(void) {
	Pattern p = pattern_random_of(3, K_QUILT);
	p.coloring = C_GRADIENT, p.shape = G_SPIRAL;
	CHECK(pattern_is_odd(&p));
	p.shape = G_LINEAR;
	CHECK(!pattern_is_odd(&p));
	p.shape = G_SPIRAL, p.coloring = C_FACETS;
	CHECK(!pattern_is_odd(&p));
	p = pattern_random_of(3, K_STRIPES); /* no mosaic, and its spirals were marked good */
	p.coloring = C_GRADIENT, p.shape = G_SPIRAL;
	CHECK(!pattern_is_odd(&p));
	p = pattern_random_of(3, K_BRICKS);
	p.coloring = C_TILED, p.variant = V_BASKET, p.size = 60;
	CHECK(pattern_is_odd(&p));
	p.variant = V_RUNNING;
	CHECK(!pattern_is_odd(&p));
	p = pattern_random_of(3, K_SQUARES);
	p.coloring = C_PALETTE;
	CHECK(pattern_is_odd(&p));
	p = pattern_random_of(3, K_HEXAGONS);
	p.coloring = C_PALETTE, p.share_count = p.color_count = 4;
	for (int i = 0; i < 4; i++) p.shares[i] = 1;
	CHECK(!pattern_is_odd(&p));
	p.shares[2] = 5;
	CHECK(pattern_is_odd(&p));
	p.coloring = C_TILED;
	CHECK(pattern_is_odd(&p));
	const struct { int kind, odd, fine; } styles[] = {{K_TRUCHET, V_HALVES, V_ARCS}, {K_INDUSTRIAL, V_ICONS, V_SHEET},
		{K_BOTANICAL, BOTANICAL_WREATH, BOTANICAL_MEADOW}, {K_MARBLING, WHIRL, CURLS},
		{K_MARBLING, HEARTS, FLAMES}, {K_MARBLING, BLOOMS, STONES}, {K_MARBLING, AGATE, COMBED}};
	for (size_t i = 0; i < sizeof styles / sizeof *styles; i++) {
		p = pattern_random_of(3, styles[i].kind);
		p.variant = styles[i].odd;
		CHECK(pattern_is_odd(&p));
		p.variant = styles[i].fine;
		CHECK(!pattern_is_odd(&p));
	}
	p = pattern_random_of(3, K_BLACK_HOLE);
	for (int sky = 0; sky < HOLE_SKIES; sky++) {
		p.black_hole.sky = sky;
		CHECK(pattern_is_odd(&p) == (sky == HOLE_STRIPES || sky == HOLE_GRID || sky == HOLE_ROUNDS || sky == HOLE_CHECKS));
	}
	const struct { int style, count, colors; double strips, turn, swirl, wobble, bands; bool is_odd; } shapes[] = {
		{MID_HILLS, 4, 5, 0, 0, 0, 0, 0, false}, {MID_HILLS, 4, 5, 0.2, 0, 0, 0, 0, true}, {MID_HILLS, 4, 2, 0, 12, 90, 0.3, 3, false}, {MID_TOTEM, 7, 5, 0, 0, 0, 0, 3, false},
		{MID_TOTEM, 7, 5, 0, 12, 0, 0, 3, true}, {MID_TOTEM, 7, 5, 0, 0, 90, 0, 0, true}, {MID_TOTEM, 7, 5, 0, 0, 0, 0.3, 0, true}, {MID_TOTEM, 4, 5, 0, 0, 0, 0.3, 0, false},
		{MID_RIBBONS, 4, 5, 0, 12, 0, 0, 3, true}, {MID_MIX, 4, 2, 0, 0, 0, 0, 0, true}, {MID_MIX, 4, 3, 0, 0, 0, 0, 0, false}, {MID_MIX, 4, 3, 0, 0, -90, 0, 0, true},
		{MID_ATOMIC, 5, 4, 0, 0, 0, 0, 0, false}, {MID_ATOMIC, 5, 4, 0, 0, 0, 0, 3, true}};
	for (size_t i = 0; i < sizeof shapes / sizeof *shapes; i++) {
		p = pattern_random_of(3, K_MID_CENTURY);
		p.variant = shapes[i].style, p.count = shapes[i].count, p.color_count = shapes[i].colors;
		MidCentury *c = &p.mid_century;
		c->strip_slide = shapes[i].strips, c->band_turn = shapes[i].turn, c->swirl = shapes[i].swirl, c->wobble = shapes[i].wobble, c->band_count = shapes[i].bands;
		CHECK(pattern_is_odd(&p) == shapes[i].is_odd);
	}
	p = pattern_random_of(3, K_MID_CENTURY); /* arches in a row, and not one far larger */
	p.variant = MID_ARCHES, p.mid_century = (MidCentury){0}, p.seed = 5097;
	CHECK(!pattern_is_odd(&p));
	p.seed = 9043;
	CHECK(pattern_is_odd(&p));
	p = pattern_random_of(3, K_PETALS);
	p.variant = PETALS_PINECONE, p.size = 78, p.petals.bloom_count = 1, p.petals.colors_by = PETALS_SPIRALS, p.petals.arm_count = 13;
	p.petals.blooms[0].x = p.petals.blooms[0].y = 0.5;
	CHECK(pattern_is_odd(&p));
	p.petals.arm_count = 34;
	CHECK(!pattern_is_odd(&p));
	p.petals.arm_count = 13, p.petals.colors_by = PETALS_OUTWARD;
	CHECK(!pattern_is_odd(&p));
	p = pattern_random_of(3, K_RIDGELINES);
	p.ridgelines.room_beside = 0.15;
	CHECK(pattern_is_odd(&p));
	p.ridgelines.room_beside = 0;
	CHECK(!pattern_is_odd(&p));
	p = pattern_random_of(3, K_SPLIT_COLOR);
	p.split.slip_distance = 0.3;
	CHECK(pattern_is_odd(&p));
	p.split.slip_distance = 0;
	CHECK(!pattern_is_odd(&p));
	p = pattern_random_of(3, K_SPECTROGRAM);
	p.variant = SPECTROGRAM_BIRDSONG, p.colors[0] = (Rgba){0xf3, 0xec, 0xdc, 0xff};
	CHECK(pattern_is_odd(&p));
	p.colors[0] = (Rgba){0x04, 0x07, 0x0c, 0xff};
	CHECK(!pattern_is_odd(&p));
	/* Mixed planks, but not those of one wood. */
	p = pattern_random_of(3, K_HERRINGBONE);
	p.coloring = C_PALETTE, p.has_lines = true, p.color_count = 3;
	for (int i = 0; i < 3; i++) p.colors[i] = (Rgba){(uint8_t)(150 + i * 20), (uint8_t)(110 + i * 20), (uint8_t)(60 + i * 20), 255};
	CHECK(!pattern_is_odd(&p));
	p.colors[1] = (Rgba){20, 60, 200, 255};
	CHECK(pattern_is_odd(&p));
	/* A metro of straight lines on a plain page, and each thing that spoils one. */
	for (int i = 0; i < 9; i++) {
		p = pattern_random_of(3, K_METRO);
		Metro *o = &p.metro;
		o->name_share = o->zone_count = o->slip = o->melt = o->unravel = 0, p.count = 7, p.variant = METRO_GRID;
		if (i == 1) p.count = 2;
		if (i == 2) o->name_share = 0.5;
		if (i == 3) o->zone_count = 2;
		if (i == 4) o->slip = 0.1;
		if (i == 5) o->melt = 0.2;
		if (i >= 6) o->unravel = 0.3;
		if (i == 7) p.variant = METRO_TRUNK;
		if (i == 8) p.variant = METRO_ORBITAL;
		CHECK(pattern_is_odd(&p) == (i >= 1 && i <= 6));
	}
	/* A few high waves, and not many of them, low ones or lines. */
	for (int i = 0; i < 2; i++) {
		p = pattern_random_of(3, i ? K_PEAKS : K_WAVES);
		p.variant = V_BANDS, p.count = 4, p.height = 0.86;
		CHECK(pattern_is_odd(&p));
		p.count = 7, p.size = 90;
		CHECK(!pattern_is_odd(&p));
		p.count = 4, p.height = 0.5;
		CHECK(!pattern_is_odd(&p));
		p.height = 0.86, p.size = 90, p.variant = V_LINES;
		CHECK(!pattern_is_odd(&p));
	}

	Settings s = settings_default();
	int before = 0, after = 0;
	for (uint32_t i = 0; i < 400; i++) {
		uint64_t used, none = 0;
		p = settings_pick_unlike(&s, i * 7919, &none, 0, &used);
		before += pattern_is_odd(&p);
		p = settings_pick_good(&s, i * 7919, &none, 0, 1920, 1080, &used);
		after += pattern_is_odd(&p);
		p = settings_try_good(&s, i % 2 ? K_SQUARES : K_BLACK_HOLE, -1, i * 7919, 1920, 1080, &used);
		after += pattern_is_odd(&p);
	}
	if (before < 20 || after) printf("odd: %d, then %d\n", before, after);
	CHECK(before >= 20 && after == 0);
}

/* Colours that go round the very middle of a mosaic: never in some, now and then in others, and to one side they're fine. */
static void brings_some_seldom(void) {
	const struct { int kind; bool never; } mosaics[] = {{K_SQUARES, true}, {K_BRICKS, true}, {K_TRIANGLES, true}, {K_PENROSE, false}, {K_CUBES, false}};
	for (size_t i = 0; i < sizeof mosaics / sizeof *mosaics; i++) {
		Pattern p = pattern_random_of(3, mosaics[i].kind);
		p.coloring = C_GRADIENT, p.shape = G_RADIAL, p.has_lines = false, p.center_x = p.center_y = 0.5;
		CHECK(pattern_is_odd(&p) == mosaics[i].never && pattern_is_scarce(&p));
		p.center_x = 0.3;
		CHECK(!pattern_is_odd(&p) && !pattern_is_scarce(&p));
	}
	Settings s = settings_default();
	int before = 0, after = 0;
	for (uint32_t i = 0; i < 150; i++) {
		uint64_t used;
		Pattern p = settings_try(&s, K_INDUSTRIAL, 2, i * 7919, &used);
		before += pattern_is_scarce(&p);
		p = settings_try_good(&s, K_INDUSTRIAL, 2, i * 7919, 1920, 1080, &used);
		after += pattern_is_scarce(&p);
	}
	if (after * 2 > before || !after) printf("scarce: %d, then %d\n", before, after);
	CHECK(after && after * 2 < before);
}

/* A mosaic that ends in a corner all black or white, unless lines go on there, and lights that are burnt out. */
static void passes_over_blank_corners(void) {
	Pattern p = pattern_random_of(3, K_SQUARES);
	p.coloring = C_GRADIENT, p.shape = G_LINEAR, p.angle = 45, p.has_lines = false, p.size = 60, p.color_count = 2;
	p.colors[0] = (Rgba){0x20, 0x40, 0x80, 0xff}, p.colors[1] = (Rgba){0x90, 0xb0, 0xe0, 0xff};
	CHECK(pattern_worth(&p, 100, 1920, 1080) >= 1);
	p.colors[1] = (Rgba){0xff, 0xff, 0xff, 0xff}, p.colors[0] = (Rgba){0x90, 0xb0, 0xe0, 0xff};
	p.color_count = 3, p.colors[2] = p.colors[1];
	CHECK(pattern_worth(&p, 100, 1920, 1080) < 1);
	p.has_lines = true;
	CHECK(pattern_worth(&p, 100, 1920, 1080) >= 1);
	p.has_lines = false, p.colors[1] = p.colors[2] = (Rgba){0, 0, 0, 0xff};
	CHECK(pattern_worth(&p, 100, 1920, 1080) < 1);
}

/* Marked too empty: a small thing in the middle of nothing, and dots of which a good part are black. Seeds of Skifte 2.0. */
static void passes_over_bare_ones(void) {
	Settings s = settings_default();
	const uint64_t bare[] = {2533276232732949, 2533277115269336, 2533277645465338, /* dots */
		4785077283968615, 7318353381011306, 7318352276178013, 7318351517294517, /* coral */ 1970328465021698, 1407376917069170 /* dither */};
	const uint64_t full[] = {4222128389989207, 1688853677964677, 7318351387901168, 7318352972704178, 2251800754655969, 281479037492639};
	for (size_t i = 0; i < sizeof bare / sizeof *bare; i++) CHECK(worth_of(&s, bare[i] | SEED_V20) < 1);
	for (size_t i = 0; i < sizeof full / sizeof *full; i++) CHECK(worth_of(&s, full[i] | SEED_V20) >= 1);
}

int main(void) {
	passes_over_odd_ones();
	passes_over_bare_ones();
	brings_some_seldom();
	passes_over_blank_corners();
	passes_over_flicker();
	passes_over_busy_ones();
	passes_over_seams();
	goes_with_windows();
	tells_empty_ones();
	passes_over_them();
	gives_what_there_is();
	CHECK_DONE();
}
