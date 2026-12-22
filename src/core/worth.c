#include "worth.h"

#include <math.h>
#include <stdlib.h>

#include "num.h"
#include "raster.h"

enum { AREA = 192 * 108, ACROSS = 8, DOWN = 6, PASSES = 4 };
/* Chosen by eye, from 12,400 patterns: about 1 in 200 is below one of these. */
#define FAINTEST 5.0   /* how far colours are from their average, of 255 */
#define FEWEST 7       /* of the 48 parts of the screen, how many have anything in them */
#define SEEN 12        /* a difference in a colour that shows */

double pattern_worth(const Pattern *pattern, int percent, int screen_w, int screen_h) {
	if (screen_w < 1 || screen_h < 1) return 1;
	double aspect = fmin(fmax((double)screen_w / screen_h, 0.1), 10);
	int w = (int)sqrt(AREA * aspect), h = AREA / w;
	uint8_t *pixels = malloc((size_t)w * h * 4);
	/* Without the memory for this there's none to draw it large either. */
	if (!pixels || !draw_preview_of(pattern, percent, screen_w, screen_h, w, h, pixels)) {
		free(pixels);
		return 1;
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
	return fmin(sqrt(fmax(squares - same, 0) / count) / FAINTEST, (double)parts / FEWEST);
}

typedef struct {
	const Settings *settings;
	const uint64_t *others; /* or NULL: then it's of this kind and set */
	int count, kind, set;
} Wish;

static Pattern pick_good(const Wish *wish, uint64_t seed, int w, int h, uint64_t *used) {
	Rng rng = rng_make((double)(uint32_t)seed * 17 + 29);
	Pattern best = {0};
	double most = -1;
	for (int i = 0; i < PASSES && most < 1; i++) {
		uint64_t tried;
		Pattern p = wish->others ? settings_pick_unlike(wish->settings, seed, wish->others, wish->count, &tried) :
			settings_try(wish->settings, wish->kind, wish->set, seed, &tried);
		double worth = pattern_worth(&p, wish->settings->look.size, w, h);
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
