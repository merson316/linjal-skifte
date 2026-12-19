/* Prints what the pattern engine makes, in the form of the files in tests/fixtures. */
#include <stdio.h>
#include <string.h>

#include "core/num.h"
#include "core/pattern.h"

static const char *const KINDS[] = {"triangles", "shards", "splinters", "squares", "hexagons",
	"stripes", "rays", "waves", "peaks", "steps", "bubbles", "rings", "dots", "blobs", "wash"};
static const char *const COLORINGS[] = {"gradient", "palette", "facets"};
static const char *const SHAPES[] = {"linear", "radial", "conic", "spiral"};
static const char *const LINES[] = {"solid", "dashed", "dotted"};

static void print_color(Rgba c) { printf(" #%02x%02x%02x%02x", c.r, c.g, c.b, c.a); }

static void dump_num(void) {
	const double seeds[] = {0, 1, 4294967295.0, 999999999.0 * 2654435761.0 + 17};
	for (int i = 0; i < 4; i++) {
		Rng rng = rng_make(seeds[i]);
		printf("%.0f", seeds[i]);
		for (int k = 0; k < 5; k++) printf(" %.17f", rng_next(&rng));
		printf("\n");
	}
	const double xs[] = {-0.5, 2.5, -2.5, 0.49};
	for (int i = 0; i < 4; i++) printf("round %g\n", js_round(xs[i]) + 0.0);
	const char *texts[] = {"", "1:0", "4138:27"};
	for (int i = 0; i < 3; i++) printf("hash %.17f\n", hash_unit(texts[i]));
}

static void print_options(uint32_t seed) {
	Pattern p = pattern_random(seed);
	printf("%u %s %.17g %.17g %d %.17g %.17g %s %s %d %.17g %s %u", seed, KINDS[p.kind], p.size,
		p.stray, p.count, p.height, p.angle, COLORINGS[p.coloring], SHAPES[p.shape], p.has_lines,
		p.line_width, LINES[p.line], p.seed);
	for (int i = 0; i < p.color_count; i++) print_color(p.colors[i]);
	printf("\n");
}

static void dump_options(void) {
	for (uint32_t s = 0; s < 2000; s++) print_options(s);
	for (uint32_t s = 999990000; s <= 999999999; s += 997) print_options(s);
}

int main(int argc, char **argv) {
	const struct {
		const char *name;
		void (*dump)(void);
	} all[] = {{"num", dump_num}, {"options", dump_options}};
	for (size_t i = 0; argc == 2 && i < sizeof all / sizeof *all; i++) {
		if (strcmp(argv[1], all[i].name) == 0) {
			all[i].dump();
			return 0;
		}
	}
	fprintf(stderr, "dump: no such output\n");
	return 2;
}
