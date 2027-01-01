/* Prints what the pattern engine makes, in the form of the files in tests/fixtures. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/crop.h"
#include "core/cutout.h"
#include "core/link.h"
#include "core/kinds.h"
#include "core/color.h"
#include "core/mesh.h"
#include "core/num.h"
#include "core/own.h"
#include "core/pattern.h"
#include "core/scene.h"
#include "core/raster.h"
#include "core/v8sort.h"

static const char *const COLORINGS[] = {"gradient", "palette", "facets", "tiled"};
static const char *const SHAPES[] = {"linear", "radial", "conic", "spiral"};
static const char *const LINES[] = {"solid", "dashed", "dotted"};
static const char *const MARKS[] = {"mixed", "strip", "circle", "square", "diamond", "triangle",
	"hexagon", "star", "cross", "ring", "dash", "split", "half", "pill", "character"};
static const char *const CAPS[] = {"butt", "round", "square"};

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

enum Age { FIRST, V1, V13, V14, V15, V16, V17, V18, V20, NOW };

static void print_own(const OwnGroup *group, const void *held, int from) {
	for (int i = from; i < group->count; i++) printf(" %.17g", *own_at((void *)held, &group->own[i]));
}

/* The oldest seeds' have less to print, and those of 1.0 no shares. */
static void print_options(uint32_t seed, const Pattern *p, enum Age age) {
	bool v1 = age == V1, lines = p->has_lines;
	const char *variant = !KINDS[p->kind].variant_count ? "-" :
		age >= V15 ? pattern_linjal_variant(p, &lines) : KINDS[p->kind].variants[p->variant];
	printf("%u %s %.17g %.17g %d %.17g %.17g %s %s %d %.17g %s", seed, KINDS[p->kind].id, p->size,
		p->stray, p->count, p->height, p->angle, COLORINGS[p->coloring], SHAPES[p->shape], lines,
		p->line_width, LINES[p->line]);
	if (!p->old)
		printf(" %s %s %.17g %.17g %.17g %.17g",
			v1 && p->kind == K_CHEVRONS ? "-" : variant, MARKS[p->mark],
			p->center_x, p->center_y, p->twist, p->gap);
	if (!p->old && !v1) {
		printf(p->share_count ? " " : " -");
		for (int i = 0; i < p->share_count; i++) printf(i ? ",%d" : "%d", p->shares[i]);
	}
	printf(" %u", p->seed);
	for (int i = 0; i < p->color_count; i++) print_color(p->colors[i]);
	if (p->kind == K_HEATMAP) {
		print_own(&OWN_HEAT, &p->heat, 0);
		print_own(&OWN_HEAT_PULSE, &p->heat, 0);
		printf(" %s", GROUND_NAMES[p->heat.grounds[0].style]);
		print_own(&OWN_GROUND, &p->heat.grounds[0], 0);
		print_own(&OWN_SPECKS, &p->heat.specks[0], 0);
	}
	if (p->kind == K_DITHER) {
		const Dither *d = &p->dither;
		printf(" %s %.17g %.17g %.17g %.17g %.17g %d %.17g %.17g %.17g %.17g %.17g", METHOD_NAMES[d->method],
			d->strength, d->scale, d->brightness, d->contrast, d->warp, d->inverts, d->edge_fade, d->shrink, d->glitch,
			d->glow_strength, d->glow_reach);
	}
	if (p->kind == K_INDUSTRIAL) {
		/* In the order of Linjal's schema: its choices are in among its numbers. */
		const Industrial *n = &p->industrial;
		const Hero *hero = &n->heroes[0];
		printf(" %.17g %.17g %s %.17g %.17g %.17g %.17g %.17g %.17g %s %s %.17g %s %.17g", n->fullness, n->accent_share,
			COMPOSITION_NAMES[n->composition], n->mark_kinds, n->icon_share, n->code_share, n->gauge_share, n->texture_share,
			n->lettering_share, ICON_SET_NAMES[n->icon_set], ICON_STYLE_NAMES[n->icon_style], n->fine_print,
			CORNERS_NAMES[n->corner_style], n->corner_size);
		printf(" %s", SUBJECT_NAMES[hero->subject]);
		print_own(&OWN_HERO, hero, 0);
		printf(" %d %s", hero->has_callouts, GUIDES_NAMES[n->guides[0].style]);
		print_own(&OWN_GUIDE, &n->guides[0], 0);
	}
	if (p->kind > K_INDUSTRIAL) {
		/* What a link says of them, in words. */
		char text[24000] = "";
		Writer w = {text, 0, sizeof text, false};
		if (p->kind == K_SASHIKO) sashiko_put(&w, p);
		if (p->kind == K_RIDGELINES) ridgelines_put(&w, p);
		if (p->kind == K_WEAVE) weave_put(&w, p);
		if (p->kind == K_ONE_LINE) one_line_put(&w, p);
		if (p->kind == K_OP_ART) op_art_put(&w, p);
		if (p->kind == K_CITY) city_put(&w, p);
		if (p->kind == K_PIXEL_LAND) pixel_land_put(&w, p);
		if (p->kind == K_GUILLOCHE) guilloche_put(&w, p);
		if (p->kind == K_ENGRAVING) engraving_put(&w, p);
		if (p->kind == K_BOTANICAL) botanical_put(&w, p);
		if (p->kind == K_SPECTROGRAM) spectrogram_put(&w, p);
		if (p->kind == K_SCANLINES) scanlines_put(&w, p);
		if (p->kind == K_GROWTH) growth_put(&w, p);
		if (p->kind == K_SPLIT_COLOR) split_color_put(&w, p);
		if (p->kind == K_LIGHT_BARS) light_bars_put(&w, p);
		if (p->kind == K_GLASS_LIGHTS) glass_lights_put(&w, p);
		if (p->kind == K_ASCII) ascii_put(&w, p);
		if (p->kind == K_READOUTS) readouts_put(&w, p);
		if (p->kind == K_FIGURES) figures_put(&w, p);
		if (p->kind == K_TURING) turing_put(&w, p);
		if (p->kind == K_CIRCUIT) circuit_put(&w, p);
		if (p->kind == K_CORAL) coral_put(&w, p);
		if (p->kind == K_MAP) map_put(&w, p);
		if (p->kind == K_FLUX) flux_put(&w, p);
		if (p->kind == K_CARVED) carved_put(&w, p);
		if (p->kind == K_BLACK_HOLE) black_hole_put(&w, p);
		if (p->kind == K_FOLDED) folded_put(&w, p);
		if (p->kind == K_WIREFRAME) wireframe_put(&w, p);
		if (p->kind == K_MARBLING) marbling_put(&w, p);
		if (p->kind == K_MID_CENTURY) mid_century_put(&w, p);
		if (p->kind == K_PETALS) petals_put(&w, p);
		if (p->kind == K_METRO) metro_put(&w, p);
		for (char *at = text; *at; at++)
			if (strchr("{}[],:\"", *at)) *at = ' ';
		/* A link has these under shorter names than the kind's. */
		if (p->kind == K_CITY) printf("  isometricCity %s", text + strlen(",\"city\""));
		else if (p->kind == K_SPLIT_COLOR) printf("  splitColor %s", text + strlen(",\"split\""));
		else printf(" %s", text);
	}
	printf("\n");
}

/* Linjal lists its newer kinds after the first ones, whatever family they're of. */
static enum Kind listed_kind(int i, enum Age age) {
	static const enum Kind LATER[] = {K_HEATMAP, K_RIDGELINES, K_DITHER, K_INDUSTRIAL, K_BOTANICAL, K_SASHIKO, K_CITY, K_WEAVE, K_ONE_LINE,
		K_PIXEL_LAND, K_GUILLOCHE, K_ENGRAVING, K_SPECTROGRAM, K_SCANLINES, K_GROWTH, K_SPLIT_COLOR, K_LIGHT_BARS, K_FOLDED, K_MID_CENTURY, K_PETALS, K_GLASS_LIGHTS, K_ASCII, K_READOUTS, K_FIGURES, K_TURING, K_CIRCUIT, K_CORAL, K_CARVED, K_BLACK_HOLE, K_MARBLING, K_MAP, K_METRO, K_FLUX, K_WIREFRAME};
	_Static_assert(sizeof LATER / sizeof *LATER == KIND_COUNT - V13_KIND_COUNT - 1, "all of them are listed");
	/* Op art is in among the older ones. */
	enum { OP_ART_AT = 22 };
	if (age >= V17 && i == OP_ART_AT) return K_OP_ART;
	if (age >= V17 && i > OP_ART_AT) i--;
	for (int k = 0, at = V13_KIND_COUNT; k < (int)(sizeof LATER / sizeof *LATER); k++) {
		if (KINDS[LATER[k]].since > (age == V15 ? 15 : age == V16 ? 16 : age == V17 ? 17 : age == V18 ? 18 : age == V20 ? 20 : 99)) continue;
		if (at++ == i) return LATER[k];
	}
	for (int k = 0, at = 0; k < KIND_COUNT; k++)
		if (!KINDS[KIND_ORDER[k]].since && at++ == i) return KIND_ORDER[k];
	return K_TRIANGLES;
}

/* Of a seed, and of one for a kind if there is one. */
static Pattern thrown(uint32_t seed, const enum Kind *kind, enum Age age) {
	if (age == V1) return pattern_random_v1(seed, kind);
	if (age == V13) return pattern_random_v13(seed, kind);
	if (age == V14) return pattern_random_v14(seed, kind);
	if (age == V15) return pattern_random_v15(seed, kind);
	if (age == V16) return pattern_random_v16(seed, kind);
	if (age == V17) return pattern_random_v17(seed, kind);
	if (age == V20) return pattern_random_v20(seed, kind);
	if (age == V18) return pattern_random_v18(seed, kind);
	return kind ? pattern_random_of(seed, *kind) : pattern_random(seed);
}

static void print_all_options(enum Age age) {
	Pattern p;
	for (uint32_t s = 0; s < 2000; s++) p = thrown(s, NULL, age), print_options(s, &p, age);
	for (uint64_t s = 4294000000u; s <= 4294967295u; s += 9973)
		p = thrown((uint32_t)s, NULL, age), print_options((uint32_t)s, &p, age);
	for (int i = 0; i < (age == NOW ? KIND_COUNT : age == V20 ? V20_KIND_COUNT : age == V18 ? V18_KIND_COUNT : age == V17 ? V17_KIND_COUNT : age == V16 ? V16_KIND_COUNT : age == V15 ? V15_KIND_COUNT : V13_KIND_COUNT); i++) {
		enum Kind kind = listed_kind(i, age);
		for (uint32_t s = 0; s < 40; s++) p = thrown(s, &kind, age), print_options(s, &p, age);
	}
}

static void dump_options(void) { print_all_options(NOW); }
static void dump_v20_options(void) { print_all_options(V20); }
static void dump_v18_options(void) { print_all_options(V18); }
static void dump_v17_options(void) { print_all_options(V17); }
static void dump_v16_options(void) { print_all_options(V16); }
static void dump_v15_options(void) { print_all_options(V15); }
static void dump_v13_options(void) { print_all_options(V13); }
static void dump_v1_options(void) { print_all_options(V1); }

static void dump_old_options(void) {
	Pattern p;
	for (uint32_t s = 0; s < 2000; s++) p = pattern_random_old(s), print_options(s, &p, FIRST);
	for (uint32_t s = 999990000; s <= 999999999; s += 997) p = pattern_random_old(s), print_options(s, &p, FIRST);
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

/* Linjal's tilings, which it lists a little otherwise than its kinds. */
static const enum Kind MESHES[] = {K_TRIANGLES, K_SHARDS, K_SPLINTERS, K_CELLS, K_SQUARES, K_HEXAGONS,
	K_CUBES, K_BRICKS, K_HERRINGBONE, K_CHEVRONS, K_QUILT, K_PENROSE, K_STRIPES, K_RAYS};
#define MESH_COUNT 14

static void print_cells(enum Kind kind, double w, double h, uint32_t seed, bool v1) {
	Arena *arena = arena_new();
	Pattern p = v1 ? pattern_random_v1(seed, &kind) : pattern_random_of(seed, kind);
	Tiling tiling = mesh_tiling(arena, &p, w, h);
	Polys cells = tiling.cells;
	double x = 0, y = 0, area = 0, shades = 0;
	for (int i = 0; i < cells.n; i++) {
		for (int k = 0; k < cells.v[i].n; k++) {
			x += cells.v[i].p[k].x;
			y += cells.v[i].p[k].y;
		}
		area += poly_area(cells.v[i]);
		if (tiling.shade) shades += tiling.shade[i] * (i % 97 + 1);
	}
	printf("%s %g %g %u %d %.17g %.17g %.17g\ntiles", KINDS[kind].id, w, h, seed, cells.n, x, y, area);
	for (p.color_count = 2; p.color_count <= 5; p.color_count++) {
		const int *tile = mesh_tiling(arena, &p, w, h).tile;
		int sum = 0;
		for (int i = 0; tile && i < cells.n; i++) sum += tile[i] * (i % 97 + 1);
		if (tile) printf(" %d", sum);
		else printf(" none");
	}
	if (tiling.shade) printf(" %.17g\n", shades);
	else printf(" none\n");
	for (int i = 0; i < cells.n; i++) {
		if (i >= 8 && i < cells.n - 8) continue;
		printf("%d %d", i, cells.v[i].n);
		for (int k = 0; k < cells.v[i].n; k++)
			printf(" %.17g %.17g", cells.v[i].p[k].x, cells.v[i].p[k].y);
		printf("\n");
	}
	arena_free(arena);
}

static void dump_cells(void) {
	for (int i = 0; i < MESH_COUNT; i++)
		for (int tall = 0; tall < 2; tall++)
			for (uint32_t seed = 1; seed <= 10; seed++)
				print_cells(MESHES[i], tall ? 1080 : 1920, tall ? 1920 : 1080, seed, false);
}

static void dump_v1_cells(void) {
	for (int tall = 0; tall < 2; tall++)
		for (uint32_t seed = 1; seed <= 10; seed++)
			print_cells(K_CHEVRONS, tall ? 1080 : 1920, tall ? 1920 : 1080, seed, true);
}

static double side_length(const Chain *c, int side) {
	Vec a = c->p[side], b = c->p[(side + 1) % c->n];
	return hypot(b.x - a.x, b.y - a.y);
}

static void print_mesh_scene(enum Kind kind, enum Coloring coloring, enum Shape shape, uint32_t seed,
	enum Age age, bool shares) {
	Arena *arena = arena_new();
	bool old = age == FIRST;
	Pattern p = old ? pattern_random_old(seed) : age == V1 ? pattern_random_v1(seed, &kind) : age == V14 ? pattern_random_v14(seed, &kind) :
		pattern_random_of(seed, kind);
	if (shares) memcpy(p.shares, (const uint8_t[]){5, 1, 3, 1, 1}, p.share_count = p.color_count);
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
	printf("%s %s %s %u %d %d %g", KINDS[kind].id, COLORINGS[coloring], SHAPES[shape], seed, cells,
		line->chain_count, line->width);
	print_color(line->color);
	printf(" %s %g %g\n", CAPS[line->cap], line->dash, line->gap);
	int step = old ? (cells + 49) / 50 : (cells + 39) / 40, skip = (line->chain_count + 19) / 20;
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
	int sides = 0;
	double whole = 0;
	for (int i = 0; i < line->chain_count; i++)
		for (int k = 0; k < line->chains[i].n - !line->chains[i].closed; k++, sides++)
			whole += side_length(&line->chains[i], k);
	if (!old) printf("line %d %.17g\n", sides, whole);
	for (int i = 0; old && i < line->chain_count; i += skip) {
		Chain c = line->chains[i];
		double length = 0;
		for (int k = 0; k < c.n - !c.closed; k++) length += side_length(&c, k);
		Vec end = c.p[c.closed ? 0 : c.n - 1];
		printf("line %d %d %d %.17g %.17g %.17g %.17g %.17g\n", i, c.n - 1 + c.closed, c.closed,
			length, c.p[0].x, c.p[0].y, end.x, end.y);
	}
	arena_free(arena);
}

static const struct {
	enum Coloring coloring;
	enum Shape shape;
	bool shares;
} LOOKS[] = {{C_GRADIENT, G_LINEAR, false}, {C_GRADIENT, G_RADIAL, false},
	{C_GRADIENT, G_CONIC, false}, {C_GRADIENT, G_SPIRAL, false}, {C_PALETTE, G_LINEAR, false},
	{C_TILED, G_LINEAR, false}, {C_FACETS, G_LINEAR, false}, {C_GRADIENT, G_LINEAR, true},
	{C_GRADIENT, G_CONIC, true}, {C_PALETTE, G_LINEAR, true}, {C_TILED, G_LINEAR, true}};
#define EVEN_LOOKS 7

static void print_looks(enum Kind kind, int count, enum Age age) {
	const uint32_t seeds[] = {3, 4, 5, 7};
	for (int i = 0; i < count; i++)
		for (int s = 0; s < 4; s++)
			print_mesh_scene(kind, LOOKS[i].coloring, LOOKS[i].shape, seeds[s], age, LOOKS[i].shares);
}

static void dump_mesh_scene(void) {
	for (int i = 0; i < MESH_COUNT; i++) {
		enum Kind kind = MESHES[i];
		bool shares = kind == K_TRIANGLES || kind == K_CHEVRONS || kind == K_STRIPES || kind == K_RAYS;
		print_looks(kind, shares ? (int)(sizeof LOOKS / sizeof *LOOKS) : EVEN_LOOKS, NOW);
	}
}

static void dump_v14_mesh_scene(void) { print_looks(K_SPLINTERS, EVEN_LOOKS, V14); }
static void dump_v1_mesh_scene(void) { print_looks(K_CHEVRONS, EVEN_LOOKS, V1); }

static void dump_old_mesh(void) {
	for (int kind = K_TRIANGLES; kind <= K_RAYS; kind++)
		for (int i = 0; i < EVEN_LOOKS; i++)
			for (uint32_t seed = 3; seed <= 5 && LOOKS[i].coloring != C_TILED; seed++)
				print_mesh_scene((enum Kind)kind, LOOKS[i].coloring, LOOKS[i].shape, seed, FIRST, false);
}

/* Sums over sides, which don't depend on their order or on which way they run. */
typedef struct {
	double length, x, y;
} Sums;

static void add_to(Sums *sums, Vec a, Vec b) {
	double length = hypot(b.x - a.x, b.y - a.y);
	sums->length += length;
	sums->x += length * (a.x + b.x) / 2000;
	sums->y += length * (a.y + b.y) / 2000;
}

/* A paint of its own: where it starts and ends, or its middle and reach, and its stops. */
static void print_paint(const Paint *paint) {
	if (paint->radius < 0) printf(" conic %.17g %.17g %.17g", paint->from.x, paint->from.y, atan2(paint->to.y - paint->from.y, paint->to.x - paint->from.x));
	else if (paint->radial) printf(" radial %.17g %.17g %.17g", paint->from.x, paint->from.y, paint->radius);
	else printf(" linear %.17g %.17g %.17g %.17g", paint->from.x, paint->from.y, paint->to.x, paint->to.y);
	for (int i = 0; i < paint->count; i++) {
		Rgba c = paint->stops[i].color;
		printf(" %.17g #%02x%02x%02x%02x", paint->stops[i].offset, c.r, c.g, c.b, c.a);
	}
}

/* Added up in the order that shape-lines.js does: an outline of a line with no width has no area, and there it's the last
 * digits that say which way it runs. */
static bool runs_back(Poly one) {
	double twice = 0;
	for (int i = 0; i < one.n; i++) {
		Vec a = one.p[i], b = one.p[(i + 1) % one.n];
		twice = twice + a.x * b.y - b.x * a.y;
	}
	return twice < 0;
}

/* How much each colour has of the picture, and where that lies on the whole. */
typedef struct {
	struct {
		Rgba color;
		double area, x, y;
	} all[MOST_COLORS * (MOST_COLORS + 1)];
	int count;
	Rgba color;
	double from, y;
} Areas;

static void add_area(void *held, double x, Rgba color) {
	Areas *a = held;
	int i = 0;
	while (i < a->count && memcmp(&a->all[i].color, &a->color, sizeof color) != 0) i++;
	if (x > a->from) {
		if (i == a->count) a->all[a->count++].color = a->color;
		a->all[i].area += x - a->from;
		a->all[i].x += (x * x - a->from * a->from) / 2;
		a->all[i].y += (x - a->from) * a->y;
	}
	a->from = x, a->color = color;
}

static int by_color(const void *a, const void *b) { return memcmp(a, b, sizeof(Rgba)); }

static void print_areas(const Cutout *cut, double w, double h) {
	enum { LINES = 8000 };
	Areas a = {0};
	for (int i = 0; i < LINES; i++) {
		a.from = 0, a.y = (i + 0.5) / LINES * h;
		cutout_walk(cut, a.y, w, add_area, &a);
		add_area(&a, w, a.color);
	}
	qsort(a.all, (size_t)a.count, sizeof *a.all, by_color);
	printf("areas");
	for (int i = 0; i < a.count; i++) {
		print_color(a.all[i].color);
		printf(" %.6f %.6f %.6f", a.all[i].area / LINES / w, a.all[i].x / LINES / w / w, a.all[i].y / LINES / w / h);
	}
	printf("\n");
}

/* `share` is the opacity of the layer it's in: Linjal has it on each shape. */
static void print_item(const Item *item, double share, enum Kind kind, double w, double h) {
	Sums sums = {0};
	if (item->type == I_RADIAL) {
		printf("radial");
		print_color(item->color);
		printf(" %.17g %.17g %.17g\n", item->center.x, item->center.y, item->radius);
		return;
	}
	if (item->type == I_DOTS) {
		for (int i = 0; i < item->spot_count; i++) {
			sums.x += item->spots[i].x * (i % 7 + 1) / 1000;
			sums.y += item->spots[i].y * (i % 7 + 1) / 1000;
		}
		printf("dots");
		print_color(item->color);
		double near = hypot(item->turned.x, item->turned.y);
		printf(" %s %.17g", MARKS[item->mark], item->size * (near > 0 ? near : 1));
		if (item->mark == M_PILL) printf(" %.17g %s", item->stretch, (const char *[]){"normal", "screen", "multiply"}[item->blend]);
		if (item->mark == M_SQUARE && item->shape.n) printf(" %.17g", item->stretch);
		printf(" %d %.17g %.17g", item->spot_count, sums.x, sums.y);
		if (item->mark == M_CHARACTER) {
			/* How much of a square as large as itself it inks, in hundredths. */
			double ink = 0;
			for (int i = 0; i < item->shape.n; i++) ink += poly_signed_area(item->shape.v[i]);
			printf(" %.17g", fabs(ink) * 100 / (item->size * item->size));
		}
		printf("\n");
		return;
	}
	if (item->type == I_SPECKS && kind == K_SPECTROGRAM) {
		/* To Linjal they're a shape of plain lines. */
		for (int i = 0; i < item->spot_count; i++) add_to(&sums, item->specks[i].from, item->specks[i].to);
		printf("line %g %.17g %s 0 0 0", item->opacity * share, item->width, CAPS[item->cap]);
		print_color(item->color);
		printf(" %.17g %.17g %.17g\n", sums.length, sums.x, sums.y);
		return;
	}
	if (item->type == I_INK) {
		const Marbled *ink = item->ink;
		double sum[8] = {0}, mean[3] = {0};
		for (int i = 0; i < ink->count; i++)
			for (int k = 0; k < 8; k++) sum[k] += ink->steps[i].n[k] * (double)(i % 7 + 1);
		/* As it's drawn, but a pixel at a time and far between: near enough on the whole. */
		for (int i = 0; i < 1024; i++) {
			float color[1][3];
			const Vec at = {((i % 32 + 0.5) / 32 - 0.5) * ink->half[0] * 2, ((i / 32 + 0.5) / 32 - 0.5) * ink->half[1] * 2};
			marbled_rows(ink, at, (Vec){1 / ink->unit, 0}, (Vec){0, 1 / ink->unit}, 1, 1, color);
			for (int k = 0; k < 3; k++) mean[k] += color[0][k] / 1024;
		}
		printf("ink %d", ink->count);
		for (int k = 0; k < 8; k++) printf(" %.17g", sum[k]);
		printf(" %.17g %.17g %d %d %.17g %d %.17g", ink->half[0], ink->half[1], ink->folds[0], ink->folds[1], ink->slid, ink->slices, ink->bleed);
		printf(" %.17g %.17g %.17g %.17g %.17g %.17g", ink->rim[0], ink->rim[1], ink->relief[0], ink->relief[1], ink->light[0], ink->light[1]);
		printf(" %.17g %.17g %.17g %d %.4f %.4f %.4f\n", ink->thinning, ink->uneven[0], ink->uneven[1], ink->seed, mean[0], mean[1], mean[2]);
		return;
	}
	if (item->type == I_AREAS) {
		print_areas(item->cut, w, h);
		return;
	}
	if (item->type == I_SPECKS) {
		double width = 0;
		for (int i = 0; i < item->spot_count; i++) {
			const Speck *speck = &item->specks[i];
			sums.x += speck->from.x / 1000;
			sums.y += speck->from.y / 1000;
			sums.length += hypot(speck->to.x - speck->from.x, speck->to.y - speck->from.y);
			width += speck->width;
		}
		printf("specks");
		print_color(item->color);
		printf(" %s %d %.17g %.17g %.17g %.17g\n", CAPS[item->cap], item->spot_count, sums.x, sums.y, width, sums.length);
		return;
	}
	const Paint *paint = item->paint;
	if (item->grain) {
		printf("grain");
		print_color(item->color);
		printf(" %.17g %.17g\n", item->opacity, item->grain->size);
		return;
	}
	if (item->type == I_FILL) {
		int points = 0, hollows = 0;
		double area = 0;
		for (int k = 0; k < item->shape.n; k++) {
			Poly one = item->shape.v[k];
			points += one.n;
			/* Land by itself is no hollow in anything, though a line that bends under its own foot turns it round, and nor is a
			 * strip of light or Truchet's arcs, whichever way they wind. */
			hollows += !((kind == K_RIDGELINES || kind == K_LIGHT_BARS || kind == K_GLASS_LIGHTS) && item->shape.n == 1) && kind != K_BOTANICAL && kind != K_TRUCHET && kind != K_PETALS && runs_back(one);
			area += poly_area(one);
			for (int at = 0; at < one.n; at++) add_to(&sums, one.p[at], one.p[(at + 1) % one.n]);
		}
		printf("fill");
		if (paint) print_paint(paint);
		else print_color(item->color);
		printf(" %g %d %d %d %.17g", item->opacity * share, item->shape.n, points, hollows, area);
	} else {
		printf("line %g %.17g %s %.17g %.17g %d", item->opacity * share, item->width, CAPS[item->cap],
			item->dash, item->gap, item->width_count);
		if (paint) print_paint(paint);
		else if (item->ramp_count) printf(" %g", item->ramp_angle);
		else print_color(item->color);
		for (int i = 0; i < item->ramp_count && !paint; i++) print_color(item->ramp[i]);
		for (int i = 0; i < item->chain_count; i++) {
			const Chain *c = &item->chains[i];
			for (int k = 0; k < c->n - !c->closed; k++) add_to(&sums, c->p[k], c->p[(k + 1) % c->n]);
		}
	}
	printf(" %.17g %.17g %.17g\n", sums.length, sums.x, sums.y);
}

/* Before what's laid otherwise than over what's under it, but for pills, which say so themselves. */
static void print_blend(enum Blend blend, const Item *item) {
	if (blend != BLEND_OVER && item->type != I_DOTS) printf("%s ", blend == BLEND_ADD ? "add" : blend == BLEND_SCREEN ? "screen" : "multiply");
}

static const Layer *glow_before(const Scene *scene, int item) {
	for (int i = 0; i < scene->layer_count; i++)
		if (scene->layers[i].glow_radius > 0 && (scene->layers[i].first == item || (scene->items[item].mark == M_CHARACTER &&
			item > scene->layers[i].first && item < scene->layers[i].first + scene->layers[i].count))) return &scene->layers[i];
	return NULL;
}

static enum Blend blend_of(const Scene *scene, int item) {
	for (int i = 0; i < scene->layer_count; i++) {
		const Layer *layer = &scene->layers[i];
		if (item >= layer->first && item < layer->first + layer->count && layer->blend) return layer->blend;
	}
	return scene->items[item].blend;
}

static double layer_opacity(const Scene *scene, int item) {
	for (int i = 0; i < scene->layer_count; i++) {
		const Layer *layer = &scene->layers[i];
		if (item >= layer->first && item < layer->first + layer->count) return layer->opacity;
	}
	return 1;
}

/* Linjal's pixels are a line of each colour, in rows: under each pixel lies every earlier colour that's right beside, over or
 * under it, so no seam shows. */
typedef struct {
	int row, from, to;
	Sums sums;
} Run;

static Cropping shown; /* where all of the grid lies in the picture, if it's cropped */

static void end_run(const PixelGrid *g, Run *run, double w) {
	double y = g->top + (run->row + 0.5) * g->cell, from = fmin(fmax(g->left + run->from * g->cell, 0), w);
	Vec a = {from, y}, b = {fmin(fmax(g->left + run->to * g->cell, 0), w), y};
	if (shown.crops) a = place_seen(&shown, a), b = place_seen(&shown, b);
	if (run->row >= 0) add_to(&run->sums, a, b);
}

static void lay_run(const PixelGrid *g, Run *run, int row, int x, double w) {
	if (run->row != row || run->to < x) {
		end_run(g, run, w);
		run->row = row;
		run->from = x;
	}
	run->to = x + 1;
}

static void print_pixels(const PixelGrid *g, double w, int before, int lines, bool shades) {
	Run *runs = calloc((size_t)g->color_count, sizeof *runs);
	if (!runs) exit(1);
	for (int i = 0; i < g->color_count; i++) runs[i].row = -1;
	for (int y = 0; y < g->rows; y++)
		for (int x = 0; x < g->columns; x++) {
			const uint16_t *at = &g->at[y * g->columns + x];
			const int beside[] = {x ? at[-1] : *at, x < g->columns - 1 ? at[1] : *at, y ? at[-g->columns] : *at,
				y < g->rows - 1 ? at[g->columns] : *at};
			lay_run(g, &runs[*at], y, x, w);
			/* And under a shade the three before it. */
			for (int i = 1; shades && i < 4; i++)
				if (*at >= i) lay_run(g, &runs[*at - i], y, x, w);
			for (int i = 0; i < 4; i++)
				if (beside[i] < *at) lay_run(g, &runs[beside[i]], y, x, w);
		}
	for (int i = 0; i < g->color_count; i++) {
		end_run(g, &runs[i], w);
		if (before + i >= 16 && before + i < lines - 6) continue;
		printf("line 1 %.17g butt 0 0 0", g->cell * (shown.crops ? shown.zoom : 1));
		print_color(g->colors[i]);
		printf(" %.17g %.17g %.17g\n", runs[i].sums.length, runs[i].sums.x, runs[i].sums.y);
	}
	free(runs);
}

/* How many lines, and those but for what's between the first 16 and the last 6. A glow has one of its
 * own, before what glows. */
static void print_scene(const Scene *scene, enum Kind kind) {
	int lines = 0, at = 0;
	for (int k = 0; k < scene->count; k++)
		lines += scene->items[k].type == I_PIXELS ? scene->items[k].grid->color_count : glow_before(scene, k) ? 2 : 1;
	printf(" %d\n", lines);
	for (int k = 0; k < scene->count; k++) {
		const Layer *glow = glow_before(scene, k);
		if (scene->items[k].type == I_PIXELS) {
			print_pixels(scene->items[k].grid, scene->w, at, lines, kind == K_GROWTH);
			at += scene->items[k].grid->color_count;
			continue;
		}
		if (glow && (at < 16 || at >= lines - 6)) printf("glow %.17g %.17g\n", glow->glow_radius, glow->glow_strength);
		at += glow != NULL;
		if (at < 16 || at >= lines - 6) print_blend(blend_of(scene, k), &scene->items[k]), print_item(&scene->items[k], layer_opacity(scene, k), kind, scene->w, scene->h);
		at++;
	}
}

/* With KIND=weave, drawings of that kind alone (tests/kind.py). */
static bool is_asked(enum Kind kind) {
	const char *only = getenv("KIND");
	return !only || strcmp(only, KINDS[kind].id) == 0;
}

static void dump_shapes(void) {
	for (int i = 0; i < KIND_COUNT * 24; i++) {
		enum Kind kind = listed_kind(i / 24, NOW);
		bool tall = i % 24 >= 12;
		uint32_t seed = (uint32_t)(i % 12) + 1;
		if (KINDS[kind].family == F_MESH || !is_asked(kind)) continue;
		Arena *arena = arena_new();
		Pattern p = pattern_random_of(seed, kind);
		/* To Linjal, bands with contour lines or without have no outlines. */
		bool bands = kind == K_CONTOURS && p.variant != V_CONTOUR_LINES && !p.has_lines;
		if (pattern_takes_outlines(&p) && !bands && kind != K_BOTANICAL && kind != K_MAP) p.has_lines = seed % 3 == 0;
		Scene scene = scene_make(arena, &p, tall ? 1080 : 1920, tall ? 1920 : 1080);
		printf("%s %g %g %u", KINDS[kind].id, scene.w, scene.h, seed);
		print_scene(&scene, kind);
		arena_free(arena);
	}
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

/* A crop's cells together, whatever colours they have, and then their lines. */
static void print_cropped_mesh(const Pattern *p) {
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, p, 1920, 1080);
	Sums sums = {0};
	int cells = 0, points = 0;
	double area = 0;
	for (int i = 0; i < scene.count; i++) {
		if (scene.items[i].type != I_MESH_CELL) continue;
		Poly one = scene.items[i].shape.v[0];
		cells++;
		points += one.n;
		area += poly_area(one);
		for (int k = 0; k < one.n; k++) add_to(&sums, one.p[k], one.p[(k + 1) % one.n]);
	}
	printf("cells %d %d %.17g %.17g %.17g %.17g\n", cells, points, area, sums.length, sums.x, sums.y);
	for (int i = 0; i < scene.count; i++)
		if (scene.items[i].type == I_LINE) print_item(&scene.items[i], 1, false, scene.w, scene.h);
	arena_free(arena);
}

/* What link-read.mjs prints for tests/ref/link-cases.txt: how Skifte reads and draws each link. */
static void dump_link_read(void) {
	static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
	printf("version %d\n", LINK_VERSION_FOLLOWED);
	FILE *file = fopen("tests/ref/link-cases.txt", "r");
	if (!file) return;
	char json[12000], link[LINK_ROOM];
	for (int i = 0; fgets(json, sizeof json, file);) {
		json[strcspn(json, "\r\n")] = 0;
		if (!json[0] || json[0] == '#') continue;
		const char *v = strstr(json, "\"v\":");
		int version = v ? atoi(v + 4) : 0;
		if (version > LINK_VERSION_FOLLOWED) {
			printf("%d newer\n", i++);
			continue;
		}
		size_t at = (size_t)sprintf(link, "https://linjal.app/patterns#"), length = strlen(json);
		for (size_t k = 0; k < length; k += 3) {
			uint32_t bits = (uint32_t)(uint8_t)json[k] << 16;
			if (k + 1 < length) bits |= (uint32_t)(uint8_t)json[k + 1] << 8;
			if (k + 2 < length) bits |= (uint8_t)json[k + 2];
			for (size_t n = 0; n < (length - k > 2 ? 4 : length - k + 1); n++) link[at++] = LETTERS[bits >> (18 - 6 * n) & 63];
		}
		link[at] = 0;
		Pattern p;
		if (link_read_how(link, &p) != LINK_READ) {
			printf("%d none\n", i++);
			continue;
		}
		const KindInfo *kind = &KINDS[p.kind];
		if (!is_asked(p.kind)) {
			i++;
			continue;
		}
		if (kind->family == F_MESH) {
			printf("%d %s %s\n", i++, kind->id, kind->variant_count ? kind->variants[p.variant] : "");
			if (!crop_is_whole(&p.crop)) print_cropped_mesh(&p);
			continue;
		}
		Arena *arena = arena_new();
		Scene scene = scene_make(arena, &p, 1920, 1080);
		shown = cropping_of(&p.crop, scene.w, scene.h);
		printf("%d %s", i++, kind->id);
		print_scene(&scene, p.kind);
		arena_free(arena);
	}
	fclose(file);
}

static void dump_link(void) {
	const int screens[][3] = {{1920, 1080, 100}, {3840, 2160, 100}, {2256, 1504, 100}, {1080, 1920, 100},
		{1366, 768, 100}, {1920, 1080, 50}, {5120, 1440, 50}};
	const char page[] = "https://linjal.app/patterns#";
	for (uint32_t i = 0; i < 800; i++) {
		uint32_t seed = i < 400 ? i : i % 200;
		const int *at = screens[seed % 7];
		Pattern p = pattern_of(seed | (i < 400 ? 0 : i < 600 ? SEED_V1 : SEED_FIRST));
		char link[LINK_ROOM];
		bool made = link_make(&p, at[2], at[0], at[1], link) && strncmp(link, page, strlen(page)) == 0;
		printf("%u %d %d %d %s\n", seed, at[0], at[1], at[2], made ? link + strlen(page) : "none");
	}
}

/* What the pixels are, on average, in blocks of 40 x 40: two of each kind, a third as large as they're laid out. */
static void dump_pictures(void) {
	enum { W = 640, H = 360, SIDE = 40 };
	uint8_t *pixels = malloc(W * H * 4);
	for (int i = 0; i < KIND_COUNT * 2; i++) {
		Pattern p = pattern_random_of((uint32_t)i % 2 ? 7 : 4, (enum Kind)(i / 2));
		if (i % 2) p.has_lines = !pattern_is_lines(&p) && p.kind != K_WASH, p.line = (enum Line)(i / 2 % 3), p.line_width = 6;
		if (!draw_pattern(&p, W, H, pixels)) return;
		printf("%s", KINDS[p.kind].id);
		for (int b = 0; b < W * H / SIDE / SIDE; b++) {
			int sums[3] = {0};
			for (int at = 0; at < SIDE * SIDE * 3; at++) sums[at % 3] += pixels[((b / 16 * SIDE + at / 3 / SIDE) * W + b % 16 * SIDE + at / 3 % SIDE) * 4 + at % 3];
			printf(" #%02x%02x%02xff", sums[2] / (SIDE * SIDE), sums[1] / (SIDE * SIDE), sums[0] / (SIDE * SIDE));
		}
		printf("\n");
	}
	free(pixels);
}

int main(int argc, char **argv) {
	const struct {
		const char *name;
		void (*dump)(void);
	} all[] = {{"num", dump_num}, {"options", dump_options}, {"old-options", dump_old_options}, {"colors", dump_colors}, {"cells", dump_cells}, {"sort", dump_sort},
		{"mesh-scene", dump_mesh_scene}, {"old-mesh", dump_old_mesh}, {"shapes", dump_shapes}, {"v1-options", dump_v1_options}, {"v13-options", dump_v13_options}, {"v15-options", dump_v15_options}, {"v16-options", dump_v16_options}, {"v17-options", dump_v17_options}, {"v18-options", dump_v18_options}, {"v20-options", dump_v20_options},
		{"v1-cells", dump_v1_cells}, {"v1-mesh-scene", dump_v1_mesh_scene}, {"v14-mesh-scene", dump_v14_mesh_scene}, {"pictures", dump_pictures}, {"link", dump_link}, {"link-read", dump_link_read}};
	for (size_t i = 0; argc == 2 && i < sizeof all / sizeof *all; i++) {
		if (strcmp(argv[1], all[i].name) == 0) {
			all[i].dump();
			return 0;
		}
	}
	fprintf(stderr, "dump: no such output\n");
	return 2;
}
