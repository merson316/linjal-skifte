#include "swatch.h"

#include <math.h>
#include <string.h>

#include "color.h"

enum { BINS = 4096 }; /* colours are gathered by the first four bits of each part */
#define TOO_CLOSE 0.07

typedef struct {
	int count;
	uint64_t sum[3];
} Bin;

static Rgba color_of(const Bin *bin) {
	uint64_t half = (uint64_t)bin->count / 2, n = (uint64_t)bin->count;
	return (Rgba){(uint8_t)((bin->sum[0] + half) / n), (uint8_t)((bin->sum[1] + half) / n),
		(uint8_t)((bin->sum[2] + half) / n), 255};
}

/* How different two colours look, from 0 to 1 or so. */
static double apart(Rgba a, Rgba b) {
	double r = a.r - b.r, g = a.g - b.g, blue = a.b - b.b;
	return sqrt((2 * r * r + 4 * g * g + 3 * blue * blue) / 9) / 255;
}

static int by_bin(Rgba c) { return c.r >> 4 << 8 | c.g >> 4 << 4 | c.b >> 4; }

void swatch_of(const uint8_t *pixels, int count, uint32_t out[4]) {
	static Bin bins[BINS]; /* too large for a stack */
	memset(bins, 0, sizeof bins);
	for (int i = 0; i < count; i++) {
		Rgba c = {pixels[i * 4 + 2], pixels[i * 4 + 1], pixels[i * 4], 255};
		Bin *bin = &bins[by_bin(c)];
		bin->count++;
		bin->sum[0] += c.r;
		bin->sum[1] += c.g;
		bin->sum[2] += c.b;
	}
	Rgba chosen[4] = {{0, 0, 0, 255}};
	int most = 0, n = 0;
	for (int i = 0; i < BINS; i++) {
		if (bins[i].count <= most) continue;
		most = bins[i].count;
		chosen[0] = color_of(&bins[i]);
	}
	for (n = 1; n < 4; n++) {
		double best = 0;
		for (int i = 0; i < BINS; i++) {
			if (bins[i].count < 1 || bins[i].count < count / 1000) continue; /* a speck of noise */
			Rgba c = color_of(&bins[i]);
			double nearest = 10;
			for (int k = 0; k < n; k++) nearest = fmin(nearest, apart(c, chosen[k]));
			/* What there's more of counts, but a small bright thing is what one remembers. */
			double worth = nearest < TOO_CLOSE ? 0 : nearest * pow((double)bins[i].count / count, 0.25);
			if (worth <= best) continue;
			best = worth;
			chosen[n] = c;
		}
		if (best == 0) break;
	}
	/* A picture of nearly one colour: lighter or darker ones of it. */
	bool dark = color_lightness(chosen[0]) < 0.6;
	for (int k = n; k < 4; k++) chosen[k] = color_shade(chosen[0], (dark ? 0.25 : -0.25) * k);
	for (int i = 1; i < 4; i++)
		for (int k = i; k > 1 && (color_lightness(chosen[k]) < color_lightness(chosen[k - 1])) == dark; k--) {
			Rgba kept = chosen[k];
			chosen[k] = chosen[k - 1];
			chosen[k - 1] = kept;
		}
	for (int i = 0; i < 4; i++) out[i] = (uint32_t)chosen[i].r << 16 | (uint32_t)chosen[i].g << 8 | chosen[i].b;
}
