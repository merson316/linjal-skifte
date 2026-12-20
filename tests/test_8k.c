#include "core/raster.h"

#include <stdlib.h>

#include "check.h"

static void draws_an_8k_screen(void) {
	uint8_t *out = malloc((size_t)7680 * 4320 * 4);
	const enum Kind kinds[] = {K_SHARDS, K_RINGS, K_BLOBS, K_FLOW, K_CONTOURS};
	for (int i = 0; i < 5; i++) {
		Pattern p = pattern_random_of(9, kinds[i]);
		CHECK(draw_pattern(&p, 7680, 4320, out));
	}
	free(out);
}

int main(void) {
	draws_an_8k_screen();
	CHECK_DONE();
}
