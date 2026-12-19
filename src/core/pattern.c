#include "pattern.h"

#include <math.h>

#include "color.h"
#include "num.h"

const char *const KIND_NAMES[KIND_COUNT] = {"Triangles", "Shards", "Splinters", "Squares",
	"Hexagons", "Stripes", "Rays", "Waves", "Peaks", "Steps", "Bubbles", "Rings", "Dots", "Blobs",
	"Colour wash"};

const char *const SET_NAMES[SET_COUNT] = {"Dusk", "Woodland", "Deep sea", "Ember", "Forest",
	"Candy", "Ice", "Neon", "Clay", "Ink", "Orchard", "Plum"};

/* Dark first. */
static const uint32_t SETS[SET_COUNT][4] = {
	{0x1d1b4b, 0x7a3cff, 0xff3d81, 0xffc53d}, {0x3a3240, 0x4e4f30, 0x7d7d2f, 0xa0977b},
	{0x04162e, 0x0b4f8a, 0x19b3c4, 0xb8f5e0}, {0x1f0a0a, 0x8a1c1c, 0xf25c1f, 0xffd36b},
	{0x0b1f17, 0x1f6b47, 0x7fc96b, 0xf2f0c4}, {0x2b1055, 0xd53f8c, 0xff9ec4, 0xfff1b8},
	{0x0a1128, 0x274690, 0x8fb8ed, 0xf1f7ff}, {0x0a0a14, 0x00e5ff, 0xff2bd6, 0xf9f871},
	{0x2d1e17, 0xa4553b, 0xe0a76f, 0xf6e7cf}, {0x101014, 0x3a3a46, 0x9a9aa8, 0xf2f2f5},
	{0x1b2a1f, 0xd1495b, 0xedae49, 0x66a182}, {0x1a0b2e, 0x5b2a86, 0xc964cf, 0xffd6f5},
};

typedef struct {
	int low, high;
} Span;

static Rgba of_hex(uint32_t hex) {
	return (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255};
}

static int pick(Rng *rng, int count) { return (int)(rng_next(rng) * count); }

static int between(Rng *rng, int low, int high) {
	return (int)js_round(low + rng_next(rng) * (high - low));
}

static double hundredths(double x) { return js_round(x * 100) / 100; }

static Span counts_of(enum Kind kind) {
	switch (kind) {
	case K_RAYS: return (Span){8, 36};
	case K_BUBBLES: return (Span){20, 140};
	case K_RINGS: return (Span){4, 14};
	case K_BLOBS: return (Span){3, 9};
	default: return (Span){3, 8};
	}
}

static Span sizes_of(enum Kind kind) {
	switch (kind) {
	case K_BUBBLES: return (Span){8, 28};
	case K_DOTS: return (Span){12, 36};
	case K_BLOBS: return (Span){50, 140};
	case K_WASH: return (Span){50, 120};
	case K_SPLINTERS: return (Span){60, 160};
	case K_WAVES:
	case K_PEAKS: return (Span){40, 140};
	case K_STEPS: return (Span){30, 100};
	default: return (Span){24, 90};
	}
}

Pattern pattern_random(uint32_t seed) {
	/* The draws are in Linjal's order, used or not: each one moves the next along. */
	Rng rng = rng_make((double)seed * 2654435761.0 + 17);
	Pattern p = {0};
	p.kind = (enum Kind)pick(&rng, KIND_COUNT);
	p.set = pick(&rng, SET_COUNT);
	bool light_first = rng_next(&rng) < 0.25;
	bool fewer = rng_next(&rng) < 0.25;
	for (int i = 0; i < 4; i++) {
		if (fewer && i == 1) continue;
		p.colors[p.color_count++] = of_hex(SETS[p.set][light_first ? 3 - i : i]);
	}
	Span counts = counts_of(p.kind), sizes = sizes_of(p.kind);
	/* Only a mesh has lines, and only for a mesh is this drawn. */
	p.has_lines = p.kind <= K_RAYS && rng_next(&rng) < 0.35;
	p.size = between(&rng, sizes.low, sizes.high);
	p.stray = hundredths(rng_next(&rng));
	p.count = between(&rng, counts.low, counts.high);
	p.height = hundredths(0.2 + rng_next(&rng) * 0.7);
	p.angle = between(&rng, -12, 12) * 15;
	p.coloring = (const enum Coloring[]){C_GRADIENT, C_GRADIENT, C_PALETTE, C_FACETS}[pick(&rng, 4)];
	p.shape = (const enum Shape[]){G_LINEAR, G_LINEAR, G_RADIAL, G_CONIC, G_SPIRAL}[pick(&rng, 5)];
	p.line_width = (const double[]){1, 1, 1.5, 2, 3}[pick(&rng, 5)];
	p.line = (const enum Line[]){L_SOLID, L_SOLID, L_DASHED, L_DOTTED}[pick(&rng, 4)];
	p.seed = (uint32_t)between(&rng, 1, 9999);
	return p;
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
