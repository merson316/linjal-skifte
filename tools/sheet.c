/* Writes pictures of some patterns: build/sheet <kind> <seed> <width> <height> [variant] > out.ppm.
 * The kind is a number, or -1 for the one the seed gives. */
#include <stdio.h>
#include <stdlib.h>

#include "core/raster.h"

int main(int argc, char **argv) {
	if (argc != 5 && argc != 6) return 2;
	int kind = atoi(argv[1]), w = atoi(argv[3]), h = atoi(argv[4]);
	uint32_t seed = (uint32_t)strtoul(argv[2], NULL, 10);
	Pattern p = kind < 0 ? pattern_random(seed) : pattern_random_of(seed, (enum Kind)kind);
	if (argc == 6) p.variant = atoi(argv[5]);
	uint8_t *pixels = malloc((size_t)w * h * 4);
	if (!pixels || !draw_pattern(&p, w, h, pixels)) return 1;
	printf("P6 %d %d 255\n", w, h);
	for (size_t i = 0; i < (size_t)w * h; i++) {
		putchar(pixels[i * 4 + 2]);
		putchar(pixels[i * 4 + 1]);
		putchar(pixels[i * 4]);
	}
	free(pixels);
}
