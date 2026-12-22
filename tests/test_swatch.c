#include "core/swatch.h"

#include <stdlib.h>

#include "core/color.h"
#include "check.h"

static void put(uint8_t *at, uint32_t rgb) {
	at[0] = (uint8_t)rgb;
	at[1] = (uint8_t)(rgb >> 8);
	at[2] = (uint8_t)(rgb >> 16);
	at[3] = 0;
}

static double light(uint32_t rgb) {
	return color_lightness((Rgba){(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255});
}

static void takes_the_main_ones(void) {
	enum { N = 10000 };
	static uint8_t pixels[N * 4];
	/* Mostly night blue, some orange and white, a little red, and one stray pixel. */
	for (int i = 0; i < N; i++)
		put(&pixels[i * 4], i < 6000 ? 0x101c30 : i < 8000 ? 0xe08030 : i < 9000 ? 0xf0f0f0 : i < 9999 ? 0xa01020 : 0x00ff00);
	uint32_t out[4];
	swatch_of(pixels, N, out);
	CHECK(out[0] == 0x101c30 && out[1] == 0xa01020 && out[2] == 0xe08030 && out[3] == 0xf0f0f0);
	/* On paper they go the other way. */
	for (int i = 0; i < N; i++) put(&pixels[i * 4], i < 6000 ? 0xf0f0f0 : i < 8000 ? 0xe08030 : i < 9000 ? 0x101c30 : 0xa01020);
	swatch_of(pixels, N, out);
	CHECK(out[0] == 0xf0f0f0 && out[1] == 0xe08030 && out[2] == 0xa01020 && out[3] == 0x101c30);
}

static void makes_do_with_little(void) {
	uint8_t pixels[400];
	uint32_t out[4];
	for (int k = 0; k < 2; k++) {
		for (int i = 0; i < 100; i++) put(&pixels[i * 4], k ? 0xffffff : 0x000000);
		swatch_of(pixels, 100, out);
		CHECK(out[0] == (k ? 0xffffffu : 0u));
		for (int i = 1; i < 4; i++) CHECK(k ? light(out[i]) < light(out[i - 1]) - 0.02 : light(out[i]) > light(out[i - 1]) + 0.02);
	}
	swatch_of(pixels, 1, out);
	CHECK(out[0] == 0xffffff);
	swatch_of(pixels, 0, out);
	CHECK(out[0] == 0);
}

int main(void) {
	takes_the_main_ones();
	makes_do_with_little();
	CHECK_DONE();
}
