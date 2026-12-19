/* Times each kind of pattern: build/bench [width height]. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "core/raster.h"

static double now(void) {
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv) {
	int w = argc > 2 ? atoi(argv[1]) : 3840, h = argc > 2 ? atoi(argv[2]) : 2160;
	uint8_t *pixels = malloc((size_t)w * h * 4);
	for (int kind = 0; kind < KIND_COUNT; kind++) {
		double worst = 0, total = 0;
		for (uint32_t seed = 1; seed <= 4; seed++) {
			Pattern p = pattern_random(seed), own = p;
			/* A seed that gives this kind, so that its sizes are as they would be. */
			for (uint32_t s = seed * 1000; own.kind != (enum Kind)kind; s++) own = pattern_random(s);
			own.has_lines = kind <= K_RAYS && seed > 2;
			own.line = seed == 3 ? L_DOTTED : L_SOLID;
			double start = now();
			if (!draw_pattern(&own, w, h, pixels)) return 1;
			double took = now() - start;
			total += took;
			if (took > worst) worst = took;
		}
		printf("%-11s mean %5.2f s, worst %5.2f s\n", KIND_NAMES[kind], total / 4, worst);
	}
	free(pixels);
}
