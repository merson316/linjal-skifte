#include <string.h>

#include "own.h"
#include "weave_parts.h"

/* The cloths, canes and ribbons that a random weave is thrown as, Linjal's patternWeaveLooks.ts. Each
 * setting at random would mostly be cloth nobody wove, so each of these is a whole recipe, with room to
 * move in. The random numbers are drawn in Linjal's order: each moves the next along. */

/* What shows between the strands first, then the warp's colours, then the weft's. */
enum Set { LOOM, RATTAN, DENIM, LINEN, HIGHLAND, PETTICOAT, NEWSPRINT, LAGOON, SHOT_SILK, MARKET_DAY, GRAPHITE, MEADOW, SETS_OWN };
static const struct {
	int count;
	uint32_t colors[5];
} WEAVE_SETS[SETS_OWN] = {
	[LOOM] = {5, {0x17222b, 0xf2e4c8, 0x1d7874, 0xe9a23b, 0xcf4a3c}},
	[RATTAN] = {4, {0x2b1a10, 0xe6c58f, 0xd3a05a, 0xefd9ae}},
	[DENIM] = {4, {0x0c1734, 0x22408a, 0x3f6bb5, 0xf1ece0}},
	[LINEN] = {4, {0xb9a98d, 0xf3ecdf, 0xe2d5bd, 0xd2c1a3}},
	[HIGHLAND] = {5, {0x0d1714, 0x17503a, 0x12264f, 0xb8232c, 0xefc648}},
	[PETTICOAT] = {4, {0x54172c, 0xf8bcc5, 0xee7c81, 0xfde9dc}},
	[NEWSPRINT] = {3, {0xefeadf, 0x17171b, 0xf7f3ea}},
	[LAGOON] = {4, {0x06262c, 0x0e8f92, 0x86d9bf, 0xf4efdc}},
	[SHOT_SILK] = {4, {0x160a2b, 0x5a2be0, 0x8f4bff, 0xff4f87}},
	[MARKET_DAY] = {5, {0x24124d, 0xff5f57, 0xffb32c, 0x22b8a6, 0xf8f5ea}},
	[GRAPHITE] = {3, {0x0a0b0d, 0x2a2d33, 0x3c4149}},
	[MEADOW] = {4, {0x1d3325, 0x7fa650, 0xd9d57a, 0xf4efd9}},
};

typedef struct {
	uint8_t sets[SETS_OWN]; /* the colours it's best in, some more than once to come oftener; any if there are none */
	int set_count;
	bool keeps_sets;   /* it's in those alone, never the colours that any kind takes */
	bool keeps_order;  /* of its colours, where it matters which is last */
	bool has_figure;   /* which shows best in two colours far apart, one each way */
	double stray, shine; /* below 0 where it says nothing of them */
} Look;
#define IN_SETS(look, ...) do { \
		static const uint8_t sets_[] = {__VA_ARGS__}; \
		memcpy((look)->sets, sets_, sizeof sets_); \
		(look)->set_count = (int)sizeof sets_; \
	} while (0)

static double share(Rng *rng, double low, double high) { return js_round((low + rng_next(rng) * (high - low)) * 100) / 100; }
static int between(Rng *rng, int low, int high) { return (int)js_round(low + rng_next(rng) * (high - low)); }
static bool chance(Rng *rng, double often) { return rng_next(rng) < often; }
static int place_in(Rng *rng, int count) { return (int)(rng_next(rng) * count); }
#define PICK(rng, type, ...) ((type)((const int[]){__VA_ARGS__})[place_in(rng, (int)(sizeof((const int[]){__VA_ARGS__}) / sizeof(int)))])
#define PICK_ORDER(rng, ...) PICK(rng, enum WeaveOrder, __VA_ARGS__)

static void size_of(Pattern *p, Rng *rng, int low, int high) { p->size = between(rng, low, high); }
static void gap_of(Pattern *p, Rng *rng, double low, double high) { p->gap = share(rng, low, high); }

/* How many a strand goes over and then under. */
static void pick_counts(Rng *rng, Weave *weave, const uint8_t (*pairs)[2], int count) {
	const uint8_t *pair = pairs[place_in(rng, count)];
	weave->draft.over_count = pair[0];
	weave->draft.under_count = pair[1];
}

/* Structures with a figure of their own that no other style's rule gives. */
static const char *const FIGURED[3][8] = {
	{"00010000", "00101000", "01010100", "10111010", "01111101", "10111010", "01010100", "00101000"}, /* Waffle */
	{"11001001", "01100011", "00110110", "10011100", "00110110", "01100011", "11001001", "10011100"}, /* Rosepath */
	{"111010", "101010", "111010", "010111", "010101", "010111"},                                    /* Lace */
};

static void throw_own_draft(Rng *rng, WeaveDraft *draft) {
	if (chance(rng, 0.8)) {
		Arena *arena = arena_new();
		Draft made = weave_random_draft(arena, rng);
		weave_rows_of(&made, draft);
		arena_free(arena);
		return;
	}
	const char *const *rows = FIGURED[place_in(rng, 3)];
	for (draft->own_rows = 0; draft->own_rows < 8 && rows[draft->own_rows]; draft->own_rows++)
		strcpy(draft->own_draft[draft->own_rows], rows[draft->own_rows]);
}

/* One of them, each as often as it's here. */
static Look throw_look(Pattern *p, Rng *rng) {
	Weave *weave = &p->weave;
	Look look = {.stray = -1, .shine = -1};
	switch (place_in(rng, 22)) {
	case 0: /* Broad ribbons, plain: few, and close in colour. */
		IN_SETS(&look, LINEN, PETTICOAT, GRAPHITE, LAGOON, RATTAN, DENIM, SHOT_SILK);
		p->variant = WEAVE_PLAIN;
		size_of(p, rng, 70, 190);
		gap_of(p, rng, 0.02, 0.09);
		weave->warp_order = PICK_ORDER(rng, ORDER_TURNS, ORDER_MIXED, ORDER_SINGLE);
		weave->warp_run = 1;
		weave->splits_colors = false;
		weave->depth = share(rng, 0.35, 0.7);
		weave->depth_reach = share(rng, 0.5, 1);
		weave->spun.roundness = share(rng, 0, 0.35);
		weave->spun.gloss = share(rng, 0.1, 0.3);
		look.shine = share(rng, 0.3, 0.6);
		break;
	case 1: /* A twill in two colours, one each way. */
		pick_counts(rng, weave, (const uint8_t[][2]){{2, 2}, {2, 2}, {3, 1}, {3, 3}, {1, 2}}, 5);
		p->variant = WEAVE_TWILL;
		size_of(p, rng, 16, 60);
		gap_of(p, rng, 0.04, 0.16);
		weave->warp_order = PICK_ORDER(rng, ORDER_SINGLE, ORDER_TURNS, ORDER_TURNS);
		weave->warp_run = between(rng, 1, 4);
		weave->splits_colors = true;
		weave->depth = share(rng, 0.3, 0.6);
		weave->spun.roundness = share(rng, 0.1, 0.6);
		weave->spun.gloss = share(rng, 0.1, 0.25);
		break;
	case 2: { /* Houndstooth, and its larger and smaller kin: a twill and two colours by turns. */
		int count = PICK(rng, int, 2, 2, 2, 3, 4);
		IN_SETS(&look, NEWSPRINT, NEWSPRINT, DENIM, HIGHLAND, PETTICOAT, MEADOW);
		p->variant = WEAVE_TWILL;
		size_of(p, rng, 12, 34);
		p->gap = look.stray = 0;
		weave->draft.over_count = weave->draft.under_count = count;
		weave->warp_order = ORDER_TURNS;
		weave->warp_run = count * 2;
		weave->splits_colors = false;
		weave->depth = chance(rng, 0.6) ? 0 : share(rng, 0.15, 0.3);
		weave->spun.gloss = look.shine = 0;
		break;
	}
	case 3: /* Checks: broad stripes both ways, their colours crossing. */
		IN_SETS(&look, NEWSPRINT, DENIM, PETTICOAT, LAGOON, MEADOW, MARKET_DAY, LINEN);
		p->variant = PICK(rng, int, WEAVE_PLAIN, WEAVE_TWILL);
		size_of(p, rng, 8, 20);
		p->gap = look.stray = 0;
		weave->warp_order = ORDER_TURNS;
		weave->warp_run = between(rng, 4, 12);
		weave->splits_colors = false;
		weave->depth = share(rng, 0.1, 0.35);
		weave->spun.gloss = share(rng, 0, 0.1);
		break;
	case 4: case 5: /* Tartans. */
		IN_SETS(&look, HIGHLAND, HIGHLAND, LOOM, MARKET_DAY, DENIM, NEWSPRINT, LAGOON);
		p->variant = WEAVE_TWILL;
		size_of(p, rng, 6, 16);
		p->gap = look.stray = 0;
		weave->warp_order = ORDER_TARTAN;
		weave->warp_run = PICK(rng, int, 6, 8, 10, 12, 16);
		weave->splits_colors = false;
		weave->depth = share(rng, 0.15, 0.4);
		weave->spun.gloss = share(rng, 0, 0.12);
		look.shine = share(rng, 0, 0.2);
		break;
	case 6: /* Log cabin. */
		IN_SETS(&look, NEWSPRINT, DENIM, RATTAN, PETTICOAT, GRAPHITE, SHOT_SILK);
		p->variant = WEAVE_PLAIN;
		size_of(p, rng, 12, 38);
		p->gap = chance(rng, 0.6) ? 0 : 0.06;
		look.stray = 0;
		weave->warp_order = ORDER_CABIN;
		weave->warp_run = between(rng, 3, 6);
		weave->splits_colors = false;
		weave->depth = chance(rng, 0.4) ? 0 : share(rng, 0.2, 0.45);
		weave->spun.gloss = share(rng, 0, 0.12);
		break;
	case 7: case 8: /* Herringbone. */
		p->variant = WEAVE_HERRINGBONE;
		size_of(p, rng, 14, 48);
		gap_of(p, rng, 0.03, 0.14);
		weave->draft.turn_every = PICK(rng, int, 4, 6, 8, 10, 12);
		weave->warp_order = PICK_ORDER(rng, ORDER_SINGLE, ORDER_TURNS);
		weave->warp_run = between(rng, 1, 4);
		weave->splits_colors = true;
		weave->depth = share(rng, 0.25, 0.6);
		weave->spun.roundness = share(rng, 0.1, 0.7);
		weave->spun.gloss = share(rng, 0.05, 0.25);
		break;
	case 9: { /* Diamonds. */
		int count = PICK(rng, int, 1, 2, 2, 3);
		weave->weft_order = PICK_ORDER(rng, ORDER_SAME, ORDER_SAME, ORDER_TURNS, ORDER_FADE);
		look.has_figure = weave->weft_order == ORDER_SAME;
		p->variant = WEAVE_DIAMOND;
		size_of(p, rng, 10, 26);
		gap_of(p, rng, 0, 0.12);
		weave->draft.over_count = count;
		weave->draft.under_count = PICK(rng, int, count, count + 1);
		weave->draft.turn_every = between(rng, 4, 11);
		weave->warp_order = ORDER_SINGLE;
		weave->weft_run = between(rng, 2, 8);
		weave->splits_colors = true;
		weave->depth = share(rng, 0.2, 0.5);
		break;
	}
	case 10: /* Satin, and what light does on it. */
		IN_SETS(&look, SHOT_SILK, SHOT_SILK, PETTICOAT, LAGOON, HIGHLAND, LOOM, MARKET_DAY);
		look.keeps_sets = true;
		p->variant = WEAVE_SATIN;
		size_of(p, rng, 10, 46);
		gap_of(p, rng, 0, 0.07);
		weave->draft.over_count = PICK(rng, int, 4, 4, 7, 7, 6);
		weave->draft.under_count = 1;
		weave->warp_order = PICK_ORDER(rng, ORDER_SINGLE, ORDER_FADE, ORDER_TURNS);
		weave->warp_run = between(rng, 1, 5);
		weave->splits_colors = true;
		weave->depth = share(rng, 0.3, 0.6);
		weave->spun.roundness = share(rng, 0.2, 0.7);
		weave->spun.gloss = share(rng, 0.15, 0.35);
		look.shine = share(rng, 0.45, 0.8);
		break;
	case 11: /* Baskets, and the ribs of an oxford. */
		pick_counts(rng, weave, (const uint8_t[][2]){{2, 2}, {2, 2}, {3, 3}, {2, 1}, {4, 4}, {4, 2}}, 6);
		IN_SETS(&look, RATTAN, LINEN, LOOM, MEADOW, PETTICOAT, MARKET_DAY);
		p->variant = WEAVE_BASKET;
		size_of(p, rng, 18, 56);
		gap_of(p, rng, 0.04, 0.14);
		look.stray = share(rng, 0, 0.45);
		weave->warp_order = PICK_ORDER(rng, ORDER_SINGLE, ORDER_MIXED);
		weave->splits_colors = true;
		weave->depth = share(rng, 0.35, 0.65);
		weave->spun.roundness = share(rng, 0.2, 0.8);
		weave->spun.gloss = share(rng, 0.1, 0.25);
		weave->spun.fiber_count = PICK(rng, int, 0, 0, 3, 5);
		break;
	case 12: /* Woven by hand: straw and splints, no two alike. */
		IN_SETS(&look, RATTAN, RATTAN, LINEN, MEADOW, DENIM);
		p->variant = PICK(rng, int, WEAVE_PLAIN, WEAVE_TWILL, WEAVE_TWILL, WEAVE_HERRINGBONE);
		size_of(p, rng, 26, 90);
		gap_of(p, rng, 0.03, 0.1);
		look.stray = share(rng, 0.4, 0.8);
		weave->warp_order = ORDER_MIXED;
		weave->warp_run = 1;
		weave->splits_colors = false;
		weave->depth = share(rng, 0.4, 0.7);
		weave->spun.roundness = share(rng, 0.1, 0.5);
		weave->spun.gloss = share(rng, 0.05, 0.2);
		weave->spun.fiber_count = between(rng, 4, 10);
		break;
	case 13: case 14: /* Chair cane. */
		IN_SETS(&look, RATTAN, RATTAN, RATTAN, LAGOON, NEWSPRINT, DENIM, MEADOW, PETTICOAT);
		p->variant = WEAVE_CANE;
		size_of(p, rng, 12, 44);
		gap_of(p, rng, 0, 0.2);
		look.stray = 0;
		weave->warp_order = ORDER_SINGLE;
		weave->splits_colors = PICK(rng, int, true, false);
		weave->depth = share(rng, 0.3, 0.6);
		weave->spun.roundness = share(rng, 0.1, 0.6);
		weave->spun.gloss = share(rng, 0.1, 0.3);
		weave->spun.fiber_count = PICK(rng, int, 0, 0, 0, 2);
		break;
	case 15: /* Strands three ways. */
		p->variant = WEAVE_HEXAGONAL;
		size_of(p, rng, 16, 80);
		gap_of(p, rng, 0, 0.25);
		look.stray = 0;
		weave->warp_order = PICK_ORDER(rng, ORDER_SINGLE, ORDER_SINGLE, ORDER_TURNS);
		weave->warp_run = between(rng, 1, 3);
		weave->splits_colors = true;
		weave->depth = share(rng, 0.3, 0.65);
		weave->spun.roundness = share(rng, 0, 0.5);
		weave->spun.gloss = share(rng, 0.1, 0.25);
		break;
	case 16: /* Cut free: pills and tiles rather than cloth. */
		p->variant = PICK(rng, int, WEAVE_HERRINGBONE, WEAVE_HERRINGBONE, WEAVE_TWILL, WEAVE_BASKET, WEAVE_DIAMOND);
		size_of(p, rng, 14, 46);
		gap_of(p, rng, 0.14, 0.32);
		look.stray = 0;
		weave->tucks_under = false;
		weave->spun.end_roundness = PICK(rng, int, 2, 2, 1, 0) / 2.0;
		weave->draft.turn_every = between(rng, 4, 8);
		weave->warp_order = PICK_ORDER(rng, ORDER_SINGLE, ORDER_TURNS, ORDER_MIXED);
		weave->warp_run = between(rng, 1, 3);
		weave->splits_colors = chance(rng, 0.7);
		weave->depth = chance(rng, 0.6) ? 0 : share(rng, 0.2, 0.45);
		weave->spun.roundness = share(rng, 0.2, 0.8);
		weave->spun.gloss = chance(rng, 0.6) ? 0 : 0.15;
		look.shine = 0;
		break;
	case 17: { /* One colour turning into another across the cloth: strand by strand as on a loom, or blended,
	            * which only suits colours with no grey between them. */
		bool is_fade = chance(rng, 0.5);
		if (is_fade) IN_SETS(&look, LOOM, MARKET_DAY, DENIM, HIGHLAND, LAGOON, NEWSPRINT);
		else IN_SETS(&look, SHOT_SILK, SHOT_SILK, PETTICOAT, LAGOON, MEADOW);
		look.keeps_sets = true;
		p->variant = PICK(rng, int, WEAVE_TWILL, WEAVE_PLAIN, WEAVE_HERRINGBONE, WEAVE_DIAMOND);
		if (is_fade) size_of(p, rng, 9, 26);
		else size_of(p, rng, 12, 60);
		gap_of(p, rng, 0, 0.08);
		weave->warp_order = is_fade ? ORDER_FADE : ORDER_BLEND;
		weave->warp_run = 1;
		weave->splits_colors = false;
		weave->depth = share(rng, 0.25, 0.5);
		weave->spun.gloss = share(rng, 0.05, 0.2);
		break;
	}
	case 18: case 19: case 20: /* Figures only a loom makes: thrown as they'd be tied up on one, or known ones. */
		look.has_figure = true;
		p->variant = WEAVE_OWN;
		size_of(p, rng, 9, 26);
		gap_of(p, rng, 0, 0.1);
		look.stray = 0;
		throw_own_draft(rng, &weave->draft);
		weave->warp_order = ORDER_SINGLE;
		weave->splits_colors = true;
		weave->depth = share(rng, 0.25, 0.5);
		weave->spun.roundness = share(rng, 0.2, 0.7);
		break;
	default: { /* Dyed along the strands: streaks of another colour through one cloth. */
		WeaveStreaks *streaks = &weave->streaks[0];
		IN_SETS(&look, DENIM, HIGHLAND, LOOM, LAGOON, MARKET_DAY, SHOT_SILK);
		look.keeps_sets = look.keeps_order = true;
		p->variant = PICK(rng, int, WEAVE_PLAIN, WEAVE_TWILL, WEAVE_TWILL, WEAVE_BASKET);
		size_of(p, rng, 16, 44);
		gap_of(p, rng, 0.04, 0.12);
		weave->warp_order = ORDER_SINGLE;
		weave->splits_colors = false;
		weave->depth = share(rng, 0.35, 0.6);
		weave->spun.roundness = share(rng, 0.2, 0.5);
		weave->spun.gloss = share(rng, 0.1, 0.25);
		streaks->share = share(rng, 0.2, 0.6);
		streaks->strands = PICK(rng, enum WeaveStrands, STRANDS_BOTH, STRANDS_BOTH, STRANDS_WARP, STRANDS_WEFT);
		streaks->length = between(rng, 3, 14);
		streaks->spacing = between(rng, 8, 34);
		streaks->softness = PICK(rng, int, 0, 0, 6, 10) / 10.0;
		streaks->color_from = STREAK_LAST;
	}
	}
	return look;
}

/* A set by one of the names that suit the look: Linjal picks another for each set it looks at. */
static enum Set pick_set(const Look *look, Rng *rng) {
	for (int set = 0; set < SETS_OWN; set++) {
		int at = place_in(rng, look->set_count ? look->set_count : SETS_OWN);
		if ((look->set_count ? look->sets[at] : at) == set) return (enum Set)set;
	}
	return LOOM;
}

void weave_look(Pattern *p, Rng *rng, bool in_set) {
	/* Mostly square to the picture, now and then on the slant, where a cloth reads as a braid. */
	static const int8_t ANGLES[12] = {0, 0, 0, 0, 0, 0, 45, -45, 45, 30, -30, 15};
	bool is_own = chance(rng, 0.8);
	double turned = rng_next(rng);
	p->angle = ANGLES[place_in(rng, 12)];
	p->weave.spun.gloss = 0.2; /* as every cloth starts, where its look says nothing of it */
	Look look = throw_look(p, rng);
	enum Set set = pick_set(&look, rng);
	double stray = share(rng, 0, 0.25);
	p->stray = look.stray < 0 ? stray : look.stray;
	/* Cane's holes only look as they do on a chair the right way up. */
	if (p->variant == WEAVE_CANE) p->angle = 0;
	if (look.shine >= 0) p->weave.shines[0].strength = look.shine;

	if ((is_own || look.keeps_sets) && !in_set) {
		p->set = SET_ITS_OWN;
		p->color_count = WEAVE_SETS[set].count;
		memset(p->colors, 0, sizeof p->colors);
		for (int i = 0; i < p->color_count; i++) {
			uint32_t rgb = WEAVE_SETS[set].colors[i];
			p->colors[i] = (Rgba){(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255};
		}
	}
	Rgba *marks = &p->colors[1];
	int count = p->color_count - 1;
	if (look.has_figure) {
		/* One of the colours, and of the rest the one least like it in lightness. */
		Rgba first = marks[(int)(turned * count)], second = marks[0];
		double light = color_lightness(first), most = fabs(color_lightness(second) - light);
		for (int i = 1; i < count; i++) {
			double apart = fabs(color_lightness(marks[i]) - light);
			if (apart > most) most = apart, second = marks[i];
		}
		memset(marks, 0, (size_t)count * sizeof *marks);
		marks[0] = first;
		marks[1] = second;
		p->color_count = 3;
	} else if (turned < 0.35 && count > 1 && !look.keeps_order) {
		/* The colours go to other strands now and then: the ground stays what shows between them. */
		Rgba first = marks[0];
		memmove(marks, marks + 1, (size_t)(count - 1) * sizeof *marks);
		marks[count - 1] = first;
	}
}
