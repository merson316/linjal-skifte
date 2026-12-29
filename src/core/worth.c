#include "worth.h"

#include <math.h>
#include <stdlib.h>

#include "color.h"
#include "num.h"
#include "raster.h"
#include "scene_parts.h"

enum { AREA = 192 * 108, ACROSS = 8, DOWN = 6, PASSES = 8, MODE_PASSES = 24 };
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
#define APART 34       /* a difference from the picture's average that counts as something */
#define MOST_SOLID 0.35
#define BLACK 14
#define FEWEST_DROPPED 12 /* of the 48 parts, for a marbled sheet: below it are 3 of 1,000, with rings at the edges only */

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
	double sum[3] = {0}, squares = 0;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			const uint8_t *at = &pixels[(y * w + x) * 4];
			int part = y * DOWN / h * ACROSS + x * ACROSS / w;
			for (int c = 0; c < 3; c++) {
				sum[c] += at[c];
				squares += at[c] * at[c];
				if (at[c] < low[part][c]) low[part][c] = at[c];
				if (at[c] > high[part][c]) high[part][c] = at[c];
			}
		}
	double count = (double)w * h, same = (sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]) / count;
	const bool bare = sparse(pattern, pixels, w * h, (double[]){sum[0] / count, sum[1] / count, sum[2] / count});
	free(pixels);
	int parts = 0;
	for (int i = 0; i < ACROSS * DOWN; i++) {
		bool any = false;
		for (int c = 0; c < 3; c++) any |= high[i][c] - low[i][c] > SEEN;
		parts += any;
	}
	Rgba mean = {(uint8_t)(sum[2] / count), (uint8_t)(sum[1] / count), (uint8_t)(sum[0] / count), 255};
	const double worth = fmin(sqrt(fmax(squares - same, 0) / count) / FAINTEST, (double)parts / FEWEST);
	/* Drops on water that nearly all fell past its edges. */
	const bool adrift = pattern->kind == K_MARBLING && parts < FEWEST_DROPPED;
	return (Measure){bare || adrift ? fmin(worth, SPARSE) : worth, color_lightness(mean)};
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
	for (int i = 0; i < (toned ? MODE_PASSES : PASSES) && most < 1; i++) {
		uint64_t tried;
		Pattern p = wish->others ? settings_pick_unlike(wish->settings, seed, wish->others, wish->count, &tried) :
			settings_try(wish->settings, wish->kind, wish->set, seed, &tried);
		Measure m = measure(&p, wish->settings->look.size, w, h);
		double worth = toned ? fmin(m.worth, suits(m.lightness, dark)) : m.worth;
		if (pattern_has_seam(&p)) worth = fmin(worth, SEAM);
		if (pattern_is_busy(&p, wish->settings->look.size)) worth = fmin(worth, BUSY);
		if (worth > most) {
			most = worth;
			best = p;
			*used = tried;
		}
		seed = (uint32_t)(rng_next(&rng) * 4294967296.0);
	}
	return best;
}

Pattern settings_pick_good(const Settings *settings, uint64_t seed, const uint64_t *others, int count, int screen_w,
	int screen_h, uint64_t *used) {
	return pick_good(&(Wish){.settings = settings, .others = others, .count = count}, seed, screen_w, screen_h, used);
}

Pattern settings_try_good(const Settings *settings, int kind, int set, uint64_t seed, int screen_w, int screen_h,
	uint64_t *used) {
	return pick_good(&(Wish){.settings = settings, .kind = kind, .set = set}, seed, screen_w, screen_h, used);
}
