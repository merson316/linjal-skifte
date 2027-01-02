#include "worth.h"

#include <math.h>
#include <stdlib.h>

#include "color.h"
#include "num.h"
#include "raster.h"
#include "scene_parts.h"

enum { AREA = 192 * 108, ACROSS = 8, DOWN = 6, PASSES = 12, MODE_PASSES = 24, ODD_PASSES = 40 };
/* Chosen by eye, from 1,000 patterns of each kind: about 1 in 40 is below one of these. */
#define FAINTEST 8.5   /* how far colours are from their average, of 255 */
#define FEWEST 7       /* of the 48 parts of the screen, how many have anything in them */
#define SEAM 0.9       /* what a pattern with a seam is worth at most: another is tried, but it beats an empty one */
#define BUSY 0.95      /* the same for one that's busy */
#define SEEN 12        /* a difference in a colour that shows */

/* The same for a carving of which hardly anything shows, and for folded paper that's mostly solid black where
 * its layers lie over each other: about 1 in 60 and 1 in 200. */
#define SPARSE 0.92
#define LEAST_FILLED 0.1
#define SCARCELY 0.2   /* how many are let through of those that are good only now and then */
#define APART 34       /* a difference from the picture's average that counts as something */
#define MOST_SOLID 0.35
#define BLACK 14
/* Of the 48 parts again, for those that may be a small thing in the middle of nothing, by what was marked too empty by
 * hand. Of a marbled sheet 3 of 1,000 are below it, with rings at the edges only. */
static const uint8_t FEWEST_OF[KIND_COUNT] = {[K_MARBLING] = 12, [K_CORAL] = 20, [K_DITHER] = 16,
	[K_INDUSTRIAL] = 9};
/* Dots get so small or dark that a part of the screen is black: how far each part is to be from their ground on
 * average, but for one. Three in four are below it. */
#define LEAST_LIT 8
static const int DOTS_GROUND[3] = {0x0b, 0x08, 0x07};

/* A mosaic or a wash, which go from edge to edge, shouldn't end in a corner that's all white. All black is below BLACK. */
#define WHITE 225
/* Where lights lie over each other they burn out to white, and a map in steps of height may be mostly one flat sea: how much of
 * either is too much. */
#define BURNT 250
#define MOST_BURNT 0.06
#define MOST_SEA 0.45

/* How light a pattern may be on the whole to go with a dark Windows, and has to be with a light one: of
 * random ones a good third are either way, and the rest between. */
#define DARK_MOST 0.5
#define LIGHT_LEAST 0.62

typedef struct {
	double worth, lightness;
} Measure;

static bool sparse(const Pattern *p, const uint8_t *pixels, int count, const double mean[3]) {
	/* Where a carving's tops are all of one colour, only its walls and shadows show. */
	const bool carved = p->kind == K_CARVED && p->carved.coloring == CARVED_BY_WALLS;
	if (!carved && p->kind != K_FOLDED) return false;
	int filled = 0, solid = 0;
	for (int i = 0; i < count; i++) {
		double most = 0;
		int lightest = 0;
		for (int c = 0; c < 3; c++) {
			most = fmax(most, fabs(pixels[i * 4 + c] - mean[c]));
			if (pixels[i * 4 + c] > lightest) lightest = pixels[i * 4 + c];
		}
		filled += most > APART;
		solid += lightest < BLACK;
	}
	return carved ? filled < count * LEAST_FILLED : solid > count * MOST_SOLID;
}

/* The greatest part of a picture that's of one colour, or nearly. */
static double flattest(const uint8_t *pixels, int count) {
	uint16_t of_each[1 << 12] = {0};
	int most = 0;
	for (int i = 0; i < count; i++) {
		const uint8_t *at = &pixels[i * 4];
		const int n = ++of_each[at[0] >> 4 << 8 | at[1] >> 4 << 4 | at[2] >> 4];
		if (n > most) most = n;
	}
	return (double)most / count;
}

static Measure measure(const Pattern *pattern, int percent, int screen_w, int screen_h) {
	const Measure unknown = {1, 0.5};
	if (screen_w < 1 || screen_h < 1) return unknown;
	double aspect = fmin(fmax((double)screen_w / screen_h, 0.1), 10);
	int w = (int)sqrt(AREA * aspect), h = AREA / w;
	uint8_t *pixels = malloc((size_t)w * h * 4);
	/* Without the memory for this there's none to draw it large either. */
	if (!pixels || !draw_preview_of(pattern, percent, screen_w, screen_h, w, h, pixels)) {
		free(pixels);
		return unknown;
	}
	uint8_t low[ACROSS * DOWN][3], high[ACROSS * DOWN][3];
	for (int i = 0; i < ACROSS * DOWN; i++)
		for (int c = 0; c < 3; c++) low[i][c] = 255, high[i][c] = 0;
	int burnt = 0;
	double sum[3] = {0}, squares = 0, lit[ACROSS * DOWN] = {0};
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			const uint8_t *at = &pixels[(y * w + x) * 4];
			int part = y * DOWN / h * ACROSS + x * ACROSS / w;
			int off = 0;
			for (int c = 0; c < 3; c++) {
				if (abs(at[c] - DOTS_GROUND[c]) > off) off = abs(at[c] - DOTS_GROUND[c]);
				sum[c] += at[c];
				squares += at[c] * at[c];
				if (at[c] < low[part][c]) low[part][c] = at[c];
				if (at[c] > high[part][c]) high[part][c] = at[c];
			}
			lit[part] += off;
			burnt += at[0] >= BURNT && at[1] >= BURNT && at[2] >= BURNT;
		}
	double count = (double)w * h, same = (sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]) / count;
	const bool bare = sparse(pattern, pixels, w * h, (double[]){sum[0] / count, sum[1] / count, sum[2] / count});
	const bool sea = pattern->kind == K_MAP && (pattern->variant == MAP_RELIEF || pattern->variant == MAP_CUT_PAPER) &&
		flattest(pixels, w * h) > MOST_SEA;
	free(pixels);
	int parts = 0;
	double darkest = INFINITY, next = INFINITY;
	for (int i = 0; i < ACROSS * DOWN; i++) {
		bool any = false;
		for (int c = 0; c < 3; c++) any |= high[i][c] - low[i][c] > SEEN;
		parts += any;
		if (lit[i] < darkest) next = darkest, darkest = lit[i];
		else next = fmin(next, lit[i]);
	}
	Rgba mean = {(uint8_t)(sum[2] / count), (uint8_t)(sum[1] / count), (uint8_t)(sum[0] / count), 255};
	double worth = fmin(sqrt(fmax(squares - same, 0) / count) / FAINTEST, (double)parts / FEWEST);
	if (pattern->kind == K_DOTS) worth = fmin(worth, next / count * ACROSS * DOWN / LEAST_LIT);
	if ((pattern->kind == K_LIGHT_BARS && burnt > count * MOST_BURNT) || sea) worth = fmin(worth, SPARSE);
	if (KINDS[pattern->kind].family == F_MESH || pattern->kind == K_WASH)
		for (int i = 0; i < 4; i++) {
			const int part = (i & 1 ? ACROSS - 1 : 0) + (i & 2 ? (DOWN - 1) * ACROSS : 0);
			const uint8_t *l = low[part], *t = high[part];
			if ((!pattern->has_lines && l[0] >= WHITE && l[1] >= WHITE && l[2] >= WHITE) || (t[0] < BLACK && t[1] < BLACK && t[2] < BLACK)) worth = fmin(worth, SPARSE);
		}
	if (bare || parts < FEWEST_OF[pattern->kind]) worth = fmin(worth, SPARSE);
	return (Measure){worth, color_lightness(mean)};
}

double pattern_worth(const Pattern *pattern, int percent, int screen_w, int screen_h) {
	return measure(pattern, percent, screen_w, screen_h).worth;
}

static double suits(double lightness, bool dark) {
	return dark ? 1 + DARK_MOST - lightness : 1 + lightness - LIGHT_LEAST;
}

double pattern_suits(const Pattern *pattern, int percent, int screen_w, int screen_h, bool dark) {
	return suits(measure(pattern, percent, screen_w, screen_h).lightness, dark);
}

bool pattern_has_seam(const Pattern *p) {
	return KINDS[p->kind].family == F_MESH && p->coloring == C_GRADIENT && p->shape == G_CONIC && p->color_count > 1;
}

/* The smallest cells that still look like cells when their colours are at random, chosen by eye as well. */
static const int LEAST_CELL[KIND_COUNT] = {
	[K_TRIANGLES] = 50, [K_SHARDS] = 45, [K_SQUARES] = 40, [K_HEXAGONS] = 40, [K_CELLS] = 42, [K_CUBES] = 60,
	[K_BRICKS] = 26, [K_HERRINGBONE] = 24, [K_CHEVRONS] = 27, [K_QUILT] = 48, [K_PENROSE] = 45, [K_PLAID] = 24,
};

/* Straight lines side by side, fine and in strong contrast to what's behind them, flicker before the eyes. */
#define LEAST_ROOM 26 /* from one to the next */
#define STRONG 0.7    /* the difference in lightness */

static bool flickers(const Pattern *p, int percent) {
	const bool stripes = p->kind == K_OP_ART && p->variant == OP_STRIPES;
	const bool lines = p->kind == K_ONE_LINE && (p->variant == V_SWITCHBACK || p->variant == V_COILED);
	if ((!stripes && !lines) || p->color_count < 2) return false;
	double most = 0;
	for (int i = 1; i < p->color_count; i++) most = fmax(most, fabs(color_lightness(p->colors[i]) - color_lightness(p->colors[0])));
	/* A stripe is as wide as its size, and so is the ground beside it. */
	return p->size * (stripes ? 2 : 1) * percent / 100 < LEAST_ROOM && most > STRONG;
}

bool pattern_is_busy(const Pattern *p, int percent) {
	if (flickers(p, percent)) return true;
	/* On paper a line round each of a glass's fine rings turns it grey. */
	if (p->kind == K_GLASS_LIGHTS && p->has_lines && !adds_light(p, p->glass_lights.mixing)) return true;
	/* A gradient or shading holds small cells together, and so do the wide stripes of a tartan. */
	bool random = p->kind == K_PLAID ? p->variant == V_GINGHAM : p->coloring == C_PALETTE || p->coloring == C_TILED;
	return random && p->size * percent / 100 < LEAST_CELL[p->kind];
}

typedef struct {
	const Settings *settings;
	const uint64_t *others; /* or NULL: then it's of this kind and set */
	int count, kind, set;
} Wish;

static Pattern pick_good(const Wish *wish, uint64_t seed, int w, int h, uint64_t *used) {
	Rng rng = rng_make((double)(uint32_t)seed * 17 + 29);
	Pattern best = {0};
	const bool toned = wish->others && wish->settings->tone, dark = settings_wants_dark(wish->settings, wish->settings->dark_now);
	double most = -10;
	int odd = 0;
	for (int i = 0; i < (toned ? MODE_PASSES : PASSES) && most < 1; i++) {
		uint64_t tried;
		Pattern p = wish->others ? settings_pick_unlike(wish->settings, seed, wish->others, wish->count, &tried) :
			settings_try(wish->settings, wish->kind, wish->set, seed, &tried);
		seed = (uint32_t)(rng_next(&rng) * 4294967296.0);
		/* There's no need to draw one of these to tell, so they're no pass, unless there's nothing else. */
		if (odd < ODD_PASSES && (pattern_is_odd(&p) || (pattern_is_scarce(&p) && rng_next(&rng) > SCARCELY))) {
			odd++;
			i--;
			continue;
		}
		Measure m = measure(&p, wish->settings->look.size, w, h);
		double worth = toned ? fmin(m.worth, suits(m.lightness, dark)) : m.worth;
		if (pattern_has_seam(&p)) worth = fmin(worth, SEAM);
		if (pattern_is_busy(&p, wish->settings->look.size)) worth = fmin(worth, BUSY);
		if (worth > most) {
			most = worth;
			best = p;
			*used = tried;
		}
	}
	return best;
}

Pattern settings_pick_good(const Settings *settings, uint64_t seed, const uint64_t *others, int count, int screen_w,
	int screen_h, uint64_t *used) {
	return pick_good(&(Wish){.settings = settings, .others = others, .count = count}, seed, screen_w, screen_h, used);
}

#define OWN_TRIES 8 /* most seeds of a kind with colours of its own give them, but not all */

Pattern settings_make(const Settings *settings, int kind, int set, uint64_t seed, const Recent *recent, int screen_w, int screen_h,
	uint64_t *used) {
	const Settings s = settings_for_making(settings, kind, set);
	Pattern p;
	for (int i = 0; i < OWN_TRIES; i++) {
		p = settings_pick_good(&s, seed + (uint64_t)i * 7919, recent->seeds, kind < 0 && set < 0 ? recent->count : 0, screen_w, screen_h, used);
		if (set != SET_ITS_OWN || p.set == set) break;
	}
	*used = seed_exact(*used, p.set);
	return p;
}

Pattern settings_try_good(const Settings *settings, int kind, int set, uint64_t seed, int screen_w, int screen_h,
	uint64_t *used) {
	return pick_good(&(Wish){.settings = settings, .kind = kind, .set = set}, seed, screen_w, screen_h, used);
}
