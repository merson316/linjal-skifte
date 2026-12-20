/* Prints what the pattern engine makes, in the form of the files in tests/fixtures. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "core/link.h"
#include "core/color.h"
#include "core/mesh.h"
#include "core/num.h"
#include "core/pattern.h"
#include "core/scene.h"
#include "core/v8sort.h"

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

static Rgba next_color(Rng *rng) {
	Rgba c = {0, 0, 0, 255};
	c.r = (uint8_t)(rng_next(rng) * 256);
	c.g = (uint8_t)(rng_next(rng) * 256);
	c.b = (uint8_t)(rng_next(rng) * 256);
	return c;
}

static void dump_colors(void) {
	const double mixes[] = {0, 0.16, 0.5, 1}, shades[] = {0.1, -0.1, 0.25, -0.25, 0.6, -0.6};
	const double shares[] = {-1, 0, 0.2, 0.5, 0.9, 1, 2};
	const Rgba set[] = {{0x1d, 0x1b, 0x4b, 255}, {0x7a, 0x3c, 0xff, 255}, {0xff, 0x3d, 0x81, 255},
		{0xff, 0xc5, 0x3d, 255}};
	Rng rng = rng_make(5);
	for (int i = 0; i < 2000; i++) {
		Rgba a = next_color(&rng), b = next_color(&rng);
		printf("#%02x%02x%02x%02x", a.r, a.g, a.b, a.a);
		print_color(b);
		for (int k = 0; k < 4; k++) print_color(color_mix(a, b, mixes[k]));
		for (int k = 0; k < 6; k++) print_color(color_shade(a, shades[k]));
		printf("\n");
	}
	for (int n = 1; n <= 4; n += n == 1 ? 2 : 1) {
		printf("ramp %d", n);
		for (int k = 0; k < 7; k++) print_color(color_ramp(set, n, shares[k]));
		printf("\n");
	}
	for (uint32_t s = 0; s < 1000; s++) {
		Rgba made[4];
		pattern_made_up_colors(s, made);
		printf("made %u", s);
		for (int k = 0; k < 4; k++) print_color(made[k]);
		printf("\n");
	}
}

static void print_cells(enum Kind kind, double w, double h, uint32_t seed) {
	Arena *arena = arena_new();
	Pattern p = pattern_random(seed);
	p.kind = kind;
	Polys cells = mesh_cells(arena, &p, w, h);
	double x = 0, y = 0, area = 0;
	for (int i = 0; i < cells.n; i++) {
		for (int k = 0; k < cells.v[i].n; k++) {
			x += cells.v[i].p[k].x;
			y += cells.v[i].p[k].y;
		}
		area += poly_area(cells.v[i]);
	}
	printf("%s %g %g %u %d %.17g %.17g %.17g\n", KINDS[kind], w, h, seed, cells.n, x, y, area);
	for (int i = 0; i < cells.n; i++) {
		if (i >= 20 && i < cells.n - 20) continue;
		printf("%d %d", i, cells.v[i].n);
		for (int k = 0; k < cells.v[i].n; k++)
			printf(" %.17g %.17g", cells.v[i].p[k].x, cells.v[i].p[k].y);
		printf("\n");
	}
	arena_free(arena);
}

static void dump_cells_of(const enum Kind *kinds, int count) {
	for (int i = 0; i < count; i++)
		for (int tall = 0; tall < 2; tall++)
			for (uint32_t seed = 1; seed <= 12; seed++)
				print_cells(kinds[i], tall ? 1080 : 1920, tall ? 1920 : 1080, seed);
}

static void dump_cells(void) {
	const enum Kind kinds[] = {K_TRIANGLES, K_SHARDS, K_SPLINTERS, K_SQUARES, K_HEXAGONS,
		K_STRIPES, K_RAYS};
	dump_cells_of(kinds, 7);
}

static void print_mesh_scene(enum Kind kind, enum Coloring coloring, enum Shape shape, uint32_t seed) {
	Arena *arena = arena_new();
	Pattern p = pattern_random(seed);
	p.kind = kind;
	p.coloring = coloring;
	p.shape = shape;
	p.has_lines = true;
	Scene scene = scene_make(arena, &p, 1920, 1080);
	int cells = 0;
	while (cells < scene.count && scene.items[cells].type == I_MESH_CELL) cells++;
	if (cells == scene.count) {
		printf("no lines\n");
		arena_free(arena);
		return;
	}
	const Item *line = &scene.items[cells];
	printf("%s %s %s %u %d %d %g", KINDS[kind], COLORINGS[coloring], SHAPES[shape], seed, cells,
		line->chain_count, line->width);
	print_color(line->color);
	printf(" %s %g %g\n", line->round_cap ? "round" : "butt", line->dash, line->gap);
	int step = (cells + 49) / 50, skip = (line->chain_count + 19) / 20;
	for (int i = 0; i < cells; i += step) {
		Poly cell = scene.items[i].shape.v[0];
		Vec at = {0, 0};
		for (int k = 0; k < cell.n; k++) {
			at.x += cell.p[k].x / cell.n;
			at.y += cell.p[k].y / cell.n;
		}
		printf("%d %d %.17g %.17g %.17g", i, cell.n, at.x, at.y, poly_area(cell));
		print_color(scene.items[i].color);
		printf("\n");
	}
	for (int i = 0; i < line->chain_count; i += skip) {
		Chain c = line->chains[i];
		double length = 0;
		for (int k = 1; k < c.n + c.closed; k++)
			length += hypot(c.p[k % c.n].x - c.p[k - 1].x, c.p[k % c.n].y - c.p[k - 1].y);
		Vec end = c.p[c.closed ? 0 : c.n - 1];
		printf("line %d %d %d %.17g %.17g %.17g %.17g %.17g\n", i, c.n - 1 + c.closed, c.closed,
			length, c.p[0].x, c.p[0].y, end.x, end.y);
	}
	arena_free(arena);
}

static void dump_mesh_scene(void) {
	const struct {
		enum Coloring coloring;
		enum Shape shape;
	} looks[] = {{C_GRADIENT, G_LINEAR}, {C_GRADIENT, G_RADIAL}, {C_GRADIENT, G_CONIC},
		{C_GRADIENT, G_SPIRAL}, {C_PALETTE, G_LINEAR}, {C_FACETS, G_LINEAR}};
	for (int kind = K_TRIANGLES; kind <= K_RAYS; kind++)
		for (int i = 0; i < 6; i++)
			for (uint32_t seed = 3; seed <= 5; seed++)
				print_mesh_scene((enum Kind)kind, looks[i].coloring, looks[i].shape, seed);
}

static void print_shapes(enum Kind kind, double w, double h, uint32_t seed) {
	Arena *arena = arena_new();
	Pattern p = pattern_random(seed);
	p.kind = kind;
	Scene scene = scene_make(arena, &p, w, h);
	printf("%s %g %g %u %d\n", KINDS[kind], w, h, seed, scene.count);
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		if (item->type == I_RADIAL) {
			printf("radial");
			print_color(item->color);
			printf(" %.17g %.17g %.17g\n", item->center.x, item->center.y, item->radius);
			continue;
		}
		double x = 0, y = 0, both = 0;
		int points = 0;
		Vec first[6];
		for (int k = 0; k < item->shape.n; k++) {
			for (int at = 0; at < item->shape.v[k].n; at++) {
				Vec v = item->shape.v[k].p[at];
				if (points < 6) first[points] = v;
				points++;
				x += v.x;
				y += v.y;
				both += v.x * v.y;
			}
		}
		printf("fill");
		print_color(item->color);
		printf(" %g %d %d %.17g %.17g %.17g", item->opacity, item->shape.n, points, x, y, both / 1000);
		for (int k = 0; k < 6 && k < points; k++) printf(" %.17g %.17g", first[k].x, first[k].y);
		printf("\n");
	}
	arena_free(arena);
}

static void dump_shapes(void) {
	const enum Kind kinds[] = {K_WAVES, K_PEAKS, K_STEPS, K_BUBBLES, K_RINGS, K_DOTS, K_BLOBS, K_WASH};
	for (int i = 0; i < 8; i++)
		for (int tall = 0; tall < 2; tall++)
			for (uint32_t seed = 1; seed <= 10; seed++)
				print_shapes(kinds[i], tall ? 1080 : 1920, tall ? 1920 : 1080, seed);
}

static double at_random(void *rng, int a, int b) {
	(void)a, (void)b;
	return rng_next(rng) - 0.5;
}

struct Counted {
	int list[900], count;
};

static double by_value(void *ctx, int a, int b) {
	struct Counted *c = ctx;
	c->count++;
	return c->list[a] - c->list[b];
}

static void dump_sort(void) {
	const int sizes[] = {0, 1, 2, 22, 33, 64, 65, 500, 1600};
	int order[1600];
	for (int s = 0; s < 9; s++) {
		for (uint32_t seed = 1; seed <= 3; seed++) {
			Rng rng = rng_make(seed);
			for (int i = 0; i < sizes[s]; i++) order[i] = i;
			v8_sort(order, sizes[s], at_random, &rng);
			printf("%d %u %.17f", sizes[s], seed, rng_next(&rng));
			for (int i = 0; i < sizes[s]; i++) printf(" %d", order[i]);
			printf("\n");
		}
	}
	for (uint32_t seed = 1; seed <= 3; seed++) {
		Rng rng = rng_make(seed);
		struct Counted c = {.count = 0};
		for (int i = 0; i < 900; i++) {
			c.list[i] = (i % 300) * 4 + (int)(rng_next(&rng) * 9);
			order[i] = i;
		}
		v8_sort(order, 900, by_value, &c);
		printf("runs %u %d", seed, c.count);
		for (int i = 0; i < 900; i++) printf(" %d", order[i]);
		printf("\n");
	}
}

static void dump_link(void) {
	const int screens[][3] = {{1920, 1080, 100}, {3840, 2160, 100}, {2256, 1504, 100}, {1080, 1920, 100},
		{1366, 768, 100}, {1920, 1080, 50}, {5120, 1440, 50}};
	const char page[] = "https://linjal.app/patterns#";
	for (uint32_t seed = 0; seed < 300; seed++) {
		const int *at = screens[seed % 7];
		Pattern p = pattern_random(seed);
		char link[LINK_ROOM];
		bool made = link_make(&p, at[2], at[0], at[1], link) && strncmp(link, page, strlen(page)) == 0;
		printf("%u %d %d %d %s\n", seed, at[0], at[1], at[2], made ? link + strlen(page) : "none");
	}
}

int main(int argc, char **argv) {
	const struct {
		const char *name;
		void (*dump)(void);
	} all[] = {{"num", dump_num}, {"options", dump_options}, {"colors", dump_colors}, {"cells", dump_cells}, {"sort", dump_sort},
		{"mesh-scene", dump_mesh_scene}, {"shapes", dump_shapes}, {"link", dump_link}};
	for (size_t i = 0; argc == 2 && i < sizeof all / sizeof *all; i++) {
		if (strcmp(argv[1], all[i].name) == 0) {
			all[i].dump();
			return 0;
		}
	}
	fprintf(stderr, "dump: no such output\n");
	return 2;
}
