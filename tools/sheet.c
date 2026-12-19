/* Writes pictures of some patterns: build/sheet <kind> <seed> <width> <height> > out.ppm. The
 * kind is a number, or -1 for the one the seed gives. */
#include <stdio.h>
#include <stdlib.h>

#include "core/raster.h"

int main(int argc, char **argv) {
	if (argc != 5) return 2;
	int kind = atoi(argv[1]), w = atoi(argv[3]), h = atoi(argv[4]);
	Pattern p = pattern_random((uint32_t)strtoul(argv[2], NULL, 10));
	if (kind >= 0) p.kind = (enum Kind)kind;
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
