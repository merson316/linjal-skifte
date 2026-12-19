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

int main(void) {
	draws_every_kind_at_every_shape();
	CHECK_DONE();
}
