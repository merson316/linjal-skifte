#include "core/raster.h"

#include <stdlib.h>
#include <string.h>

#include "check.h"

static void draws_every_kind_at_every_shape(void) {
	const int sizes[][2] = {{1, 1}, {16, 16}, {1080, 1920}, {300, 1}, {1, 300}, {16384, 64}};
	for (int s = 0; s < 6; s++) {
		int w = sizes[s][0], h = sizes[s][1];
		uint8_t *out = malloc((size_t)w * h * 4), *again = malloc((size_t)w * h * 4);
		for (int kind = 0; kind < KIND_COUNT; kind++) {
			Pattern p = pattern_random(40 + (uint32_t)kind);
			p.kind = (enum Kind)kind;
			p.has_lines = kind <= K_RAYS;
			CHECK(draw_pattern(&p, w, h, out));
			if (s == 2) {
				CHECK(draw_pattern(&p, w, h, again));
				CHECK(memcmp(out, again, (size_t)w * h * 4) == 0);
			}
		}
		free(out);
		free(again);
	}
}

static void draws_every_kind_larger_and_smaller(void) {
	const int w = 640, h = 360;
	uint8_t *usual = malloc(w * h * 4), *out = malloc(w * h * 4);
	for (int kind = 0; kind < KIND_COUNT; kind++) {
		Pattern p = pattern_random(40 + (uint32_t)kind);
		p.kind = (enum Kind)kind;
		CHECK(draw_pattern(&p, w, h, usual));
		CHECK(draw_pattern_sized(&p, 100, w, h, out) && memcmp(usual, out, w * h * 4) == 0);
		CHECK(draw_pattern_sized(&p, 50, w, h, out));
		/* These splinters are as many as there may be already. */
		CHECK(kind == K_SPLINTERS || memcmp(usual, out, w * h * 4) != 0);
		CHECK(draw_pattern_sized(&p, 200, w, h, out));
		CHECK(memcmp(usual, out, w * h * 4) != 0);
	}
	Pattern any = pattern_random(1);
	CHECK(!draw_pattern_sized(&any, 0, w, h, out));
	free(usual);
	free(out);
}

int main(void) {
	draws_every_kind_larger_and_smaller();
	draws_every_kind_at_every_shape();
	CHECK_DONE();
}
