#include "throws.h"

void throw_look(Rng *rng, const LookThrow *all, int count, int look, void *held) {
	for (const LookThrow *one = all; one < all + count; one++) {
		if (one->look != look) continue;
		const double by = one->how >= LOOK_WHOLE ? 1 : 1000, low = one->low / by, high = one->high / by;
		const double way = one->how == LOOK_SIGNED && rng_next(rng) < 0.5 ? -1 : 1;
		const double value = one->how == LOOK_SET ? low : one->how == LOOK_WHOLE ? throw_whole(rng, low, high) : throw_between(rng, low, high) * way;
		*(double *)((char *)held + one->at) = js_round(value * 100) / 100 + 0.0;
	}
}
