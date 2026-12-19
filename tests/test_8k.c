#include "core/raster.h"

#include <stdlib.h>

#include "check.h"

static void draws_an_8k_screen(void) {
	uint8_t *out = malloc((size_t)7680 * 4320 * 4);
	const enum Kind kinds[] = {K_SHARDS, K_RINGS, K_BLOBS};
	for (int i = 0; i < 3; i++) {
		Pattern p = pattern_random(9);
		p.kind = kinds[i];
		CHECK(draw_pattern(&p, 7680, 4320, out));
	}
	free(out);
}

int main(void) {
	draws_an_8k_screen();
	CHECK_DONE();
}
