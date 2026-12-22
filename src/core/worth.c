#include "worth.h"

#include <math.h>
#include <stdlib.h>

#include "color.h"
#include "num.h"
#include "raster.h"

enum { AREA = 192 * 108, ACROSS = 8, DOWN = 6, PASSES = 4, MODE_PASSES = 24 };
/* Chosen by eye, from 12,400 patterns: about 1 in 200 is below one of these. */
#define FAINTEST 5.0   /* how far colours are from their average, of 255 */
#define FEWEST 7       /* of the 48 parts of the screen, how many have anything in them */
#define SEAM 0.9       /* what a pattern with a seam is worth at most: another is tried, but it beats an empty one */
#define SEEN 12        /* a difference in a colour that shows */

/* How light a pattern may be on the whole to go with a dark Windows, and has to be with a light one: of
 * random ones a good third are either way, and the rest between. */
#define DARK_MOST 0.5
#define LIGHT_LEAST 0.62

typedef struct {
	double worth, lightness;
} Measure;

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
	free(pixels);
	double count = (double)w * h, same = (sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]) / count;
	int parts = 0;
	for (int i = 0; i < ACROSS * DOWN; i++) {
		bool any = false;
		for (int c = 0; c < 3; c++) any |= high[i][c] - low[i][c] > SEEN;
		parts += any;
	}
	Rgba mean = {(uint8_t)(sum[2] / count), (uint8_t)(sum[1] / count), (uint8_t)(sum[0] / count), 255};
	return (Measure){fmin(sqrt(fmax(squares - same, 0) / count) / FAINTEST, (double)parts / FEWEST), color_lightness(mean)};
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

typedef struct {
	const Settings *settings;
	const uint64_t *others; /* or NULL: then it's of this kind and set */
	int count, kind, set;
} Wish;

static Pattern pick_good(const Wish *wish, uint64_t seed, int w, int h, uint64_t *used) {
	Rng rng = rng_make((double)(uint32_t)seed * 17 + 29);
	Pattern best = {0};
	const bool by_mode = wish->others && wish->settings->by_mode;
	double most = -10;
	for (int i = 0; i < (by_mode ? MODE_PASSES : PASSES) && most < 1; i++) {
		uint64_t tried;
		Pattern p = wish->others ? settings_pick_unlike(wish->settings, seed, wish->others, wish->count, &tried) :
			settings_try(wish->settings, wish->kind, wish->set, seed, &tried);
		Measure m = measure(&p, wish->settings->look.size, w, h);
		double worth = by_mode ? fmin(m.worth, suits(m.lightness, wish->settings->dark_now)) : m.worth;
		if (pattern_has_seam(&p)) worth = fmin(worth, SEAM);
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
