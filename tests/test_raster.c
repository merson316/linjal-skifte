#include "core/raster.h"

#include <stdlib.h>

#include "check.h"

static const Rgba WHITE = {255, 255, 255, 255}, BLACK = {0, 0, 0, 255}, RED = {200, 30, 7, 255};

static uint8_t *pixel(uint8_t *pixels, int width, int x, int y) {
	return &pixels[(y * width + x) * 4];
}

static Scene scene_of(Item *items, int count, double w, double h) {
	return (Scene){.w = w, .h = h, .background = BLACK, .items = items, .count = count};
}

static Polys one(Poly *poly) { return (Polys){poly, 1, 1}; }

static void fills_by_exact_area(void) {
	Vec p[] = {{0.5, 0.5}, {2.5, 0.5}, {2.5, 2.5}, {0.5, 2.5}};
	Poly square = {p, 4};
	Item item = {.type = I_FILL, .color = WHITE, .opacity = 1, .shape = one(&square)};
	Scene scene = scene_of(&item, 1, 4, 4);
	uint8_t out[4 * 4 * 4];
	CHECK(raster_draw(&scene, 4, 4, out));
	CHECK_NEAR(pixel(out, 4, 1, 1)[0], 255, 0);
	CHECK_NEAR(pixel(out, 4, 0, 1)[1], 128, 1);
	CHECK_NEAR(pixel(out, 4, 1, 2)[2], 128, 1);
	CHECK_NEAR(pixel(out, 4, 0, 0)[0], 64, 1);
	CHECK_NEAR(pixel(out, 4, 2, 2)[0], 64, 1);
	CHECK_NEAR(pixel(out, 4, 3, 1)[0], 0, 0);
	CHECK_NEAR(pixel(out, 4, 1, 1)[3], 255, 0);
}

static void clips_what_lies_outside(void) {
	Vec p[] = {{-50, -50}, {60, -50}, {60, 70}, {-50, 70}};
	Poly large = {p, 4};
	Item item = {.type = I_FILL, .color = RED, .opacity = 1, .shape = one(&large)};
	Scene scene = scene_of(&item, 1, 8, 100);
	uint8_t *out = malloc(8 * 100 * 4);
	CHECK(raster_draw(&scene, 8, 100, out));
	CHECK(pixel(out, 8, 0, 0)[2] == 200 && pixel(out, 8, 7, 69)[1] == 30);
	CHECK(pixel(out, 8, 0, 71)[2] == 0);
	free(out);
}

static void leaves_no_gap_between_cells(void) {
	Vec a[] = {{0, 0}, {97, 0}, {0, 131}}, b[] = {{97, 0}, {97, 131}, {0, 131}};
	Poly first = {a, 3}, second = {b, 3};
	Item items[] = {{.type = I_MESH_CELL, .color = RED, .opacity = 1, .shape = one(&first)},
		{.type = I_MESH_CELL, .color = RED, .opacity = 1, .shape = one(&second)}};
	Scene scene = scene_of(items, 2, 97, 131);
	uint8_t *out = malloc(97 * 131 * 4);
	CHECK(raster_draw(&scene, 97, 131, out));
	int wrong = 0;
	for (int i = 0; i < 97 * 131; i++)
		wrong += out[i * 4] != 7 || out[i * 4 + 1] != 30 || out[i * 4 + 2] != 200;
	CHECK(wrong == 0);
	free(out);
}

static void blends_by_opacity(void) {
	Vec p[] = {{0, 0}, {4, 0}, {4, 4}, {0, 4}};
	Poly whole = {p, 4};
	Item items[] = {{.type = I_FILL, .color = RED, .opacity = 1, .shape = one(&whole)},
		{.type = I_FILL, .color = WHITE, .opacity = 0.85, .shape = one(&whole)}};
	Scene scene = scene_of(items, 2, 4, 4);
	uint8_t out[4 * 4 * 4];
	CHECK(raster_draw(&scene, 4, 4, out));
	CHECK_NEAR(out[2], 200 * 0.15 + 255 * 0.85, 1);
	CHECK_NEAR(out[0], 7 * 0.15 + 255 * 0.85, 1);
}

/* Outlines of one item: a seam that two share doesn't show, and one that runs back is a hole. */
static void fills_outlines_as_one(void) {
	Vec a[] = {{0, 0}, {4.5, 0}, {4.5, 8}, {0, 8}}, b[] = {{4.5, 0}, {8, 0}, {8, 8}, {4.5, 8}};
	Vec hole[] = {{1, 1}, {1, 3}, {3, 3}, {3, 1}};
	Poly all[] = {{a, 4}, {b, 4}, {hole, 4}};
	Item item = {.type = I_FILL, .color = WHITE, .opacity = 0.5, .shape = {all, 3, 3}};
	Scene scene = scene_of(&item, 1, 8, 8);
	uint8_t out[8 * 8 * 4];
	CHECK(raster_draw(&scene, 8, 8, out));
	CHECK_NEAR(pixel(out, 8, 4, 5)[0], 128, 1);
	CHECK_NEAR(pixel(out, 8, 3, 5)[0], 128, 1);
	CHECK(pixel(out, 8, 2, 2)[0] == 0);
}

static void draws_line(Item line, uint8_t *out) {
	Vec p[] = {{0, 5}, {100, 5}};
	Chain chain = {p, 2, false};
	line.type = I_LINE;
	line.color = WHITE;
	if (line.opacity == 0) line.opacity = 1;
	line.chains = &chain;
	line.chain_count = 1;
	Scene scene = scene_of(&line, 1, 100, 10);
	CHECK(raster_draw(&scene, 100, 10, out));
}

static void dashes_and_dots_lines(void) {
	uint8_t *out = malloc(100 * 10 * 4);
	draws_line((Item){.width = 4, .cap = CAP_ROUND}, out);
	CHECK(pixel(out, 100, 50, 5)[0] == 255 && pixel(out, 100, 50, 2)[0] == 0);
	CHECK(pixel(out, 100, 50, 3)[0] == 255 && pixel(out, 100, 50, 7)[0] == 0);
	draws_line((Item){.width = 2, .dash = 8, .gap = 6}, out);
	CHECK(pixel(out, 100, 4, 5)[0] == 255 && pixel(out, 100, 10, 5)[0] == 0);
	CHECK(pixel(out, 100, 18, 5)[0] == 255 && pixel(out, 100, 24, 5)[0] == 0);
	draws_line((Item){.width = 6, .dash = 0.01, .gap = 15, .cap = CAP_ROUND}, out);
	CHECK(pixel(out, 100, 15, 5)[0] == 255 && pixel(out, 100, 22, 5)[0] == 0);
	CHECK(pixel(out, 100, 17, 5)[0] > 200 && pixel(out, 100, 19, 5)[0] == 0);
	/* Round: its corner is empty where a square's would be full. */
	CHECK(pixel(out, 100, 17, 2)[0] < 100 && pixel(out, 100, 15, 2)[0] > 150);
	free(out);
}

static void tapers_and_colours_lines(void) {
	uint8_t *out = malloc(100 * 10 * 4);
	draws_line((Item){.width = 6, .widths = (Vec[]){{0, 0}, {0.5, 1}, {1, 0}}, .width_count = 3, .cap = CAP_ROUND}, out);
	CHECK(pixel(out, 100, 50, 3)[0] == 255 && pixel(out, 100, 10, 3)[0] == 0);
	CHECK(pixel(out, 100, 90, 3)[0] == 0 && pixel(out, 100, 25, 5)[0] == 255);
	/* Drawn once, however many pieces it's in. */
	draws_line((Item){.width = 4, .opacity = 0.5, .dash = 3, .gap = 0.5, .cap = CAP_ROUND}, out);
	for (int x = 2; x < 98; x++) CHECK(pixel(out, 100, x, 5)[0] <= 128);
	draws_line((Item){.width = 4, .ramp = {RED, WHITE, BLACK}, .ramp_count = 3}, out);
	CHECK_NEAR(pixel(out, 100, 0, 5)[2], 200, 2);
	CHECK_NEAR(pixel(out, 100, 25, 5)[2], 228, 2);
	CHECK_NEAR(pixel(out, 100, 75, 5)[2], 126, 2);
	draws_line((Item){.width = 4, .ramp = {RED, WHITE}, .ramp_count = 2, .ramp_angle = 180}, out);
	CHECK_NEAR(pixel(out, 100, 99, 5)[2], 200, 2);
	free(out);
}

static void fades_a_patch_without_bands(void) {
	Item item = {.type = I_RADIAL, .color = WHITE, .opacity = 1, .center = {0, 0}, .radius = 400};
	Scene scene = scene_of(&item, 1, 500, 64);
	uint8_t *out = malloc(500 * 64 * 4);
	CHECK(raster_draw(&scene, 500, 64, out));
	CHECK_NEAR(pixel(out, 500, 0, 0)[0], 0xe6, 2);
	CHECK_NEAR(pixel(out, 500, 200, 0)[0], 0x66, 2);
	CHECK(pixel(out, 500, 450, 0)[0] == 0);
	/* Between two levels, neighbouring pixels take turns. */
	int mixed = 0;
	for (int x = 250; x < 290; x++) mixed += pixel(out, 500, x, 0)[0] != pixel(out, 500, x, 1)[0];
	CHECK(mixed > 5);
	free(out);
}

static void ends_lines_as_asked(void) {
	uint8_t *out = malloc(100 * 10 * 4);
	Vec p[] = {{20, 5}, {80, 5}};
	Chain chain = {p, 2, false};
	for (int cap = CAP_BUTT; cap <= CAP_SQUARE; cap++) {
		Item line = {.type = I_LINE, .color = WHITE, .opacity = 1, .width = 6, .cap = (enum Cap)cap, .chains = &chain, .chain_count = 1};
		Scene scene = scene_of(&line, 1, 100, 10);
		CHECK(raster_draw(&scene, 100, 10, out));
		CHECK((pixel(out, 100, 18, 5)[0] == 255) == (cap != CAP_BUTT) && (pixel(out, 100, 81, 5)[0] == 255) == (cap != CAP_BUTT));
		CHECK((pixel(out, 100, 17, 2)[0] == 255) == (cap == CAP_SQUARE) && pixel(out, 100, 16, 5)[0] == 0);
	}
	/* Dashes that begin part of the way through one. */
	draws_line((Item){.width = 2, .dash = 8, .gap = 6, .dash_from = 10}, out);
	CHECK(pixel(out, 100, 1, 5)[0] == 0 && pixel(out, 100, 6, 5)[0] == 255 && pixel(out, 100, 14, 5)[0] == 0);
	/* Only inside an outline. */
	Vec q[] = {{0, 0}, {50, 0}, {50, 5}, {0, 5}};
	Poly half = {q, 4};
	Polys within = one(&half);
	draws_line((Item){.width = 6, .within = &within}, out);
	CHECK(pixel(out, 100, 40, 4)[0] == 255 && pixel(out, 100, 40, 5)[0] == 0 && pixel(out, 100, 60, 4)[0] == 0);
	free(out);
}

static void draws_dots_and_specks(void) {
	uint8_t *out = malloc(40 * 40 * 4);
	const Vec spots[] = {{10, 10}, {30, 30}};
	for (int i = 0; i < 5; i++) {
		const enum Mark mark = (const enum Mark[]){M_SQUARE, M_CIRCLE, M_DIAMOND, M_CROSS, M_RING}[i];
		Item dots = {.type = I_DOTS, .color = RED, .opacity = 1, .mark = mark, .size = 12, .spots = spots, .spot_count = 2};
		Scene scene = scene_of(&dots, 1, 40, 40);
		CHECK(raster_draw(&scene, 40, 40, out));
		CHECK((pixel(out, 40, 30, 30)[2] > 190) == (mark != M_RING) && pixel(out, 40, 20, 20)[2] == 0);
		CHECK(mark == M_RING || (pixel(out, 40, 25, 25)[2] > 100) == (mark == M_SQUARE)); /* its corner */
		CHECK((pixel(out, 40, 15, 10)[2] > 100) == (mark != M_DIAMOND));
	}
	const Speck specks[] = {{{10, 20}, {20, 20}, 4}, {{30, 10}, {30.01, 10}, 8}};
	Item item = {.type = I_SPECKS, .color = WHITE, .opacity = 1, .cap = CAP_ROUND, .specks = specks, .spot_count = 2};
	Scene scene = scene_of(&item, 1, 40, 40);
	CHECK(raster_draw(&scene, 40, 40, out));
	CHECK(pixel(out, 40, 15, 20)[0] == 255 && pixel(out, 40, 15, 23)[0] == 0 && pixel(out, 40, 32, 10)[0] == 255);
	free(out);
}

static void turns_sharply_and_clips(void) {
	enum { SIDE = 40 };
	uint8_t *out = malloc(SIDE * SIDE * 4);
	Vec p[] = {{10, 30}, {10, 10}, {30, 10}};
	Chain chain = {.p = p, .n = 3};
	Item item = {.type = I_LINE, .color = RED, .opacity = 1, .chains = &chain, .chain_count = 1, .width = 8, .cap = CAP_BUTT};
	Scene scene = scene_of(&item, 1, SIDE, SIDE);
	/* The corner's outer pixel is there when it's sharp, and what's inside it never is. */
	for (int sharp = 0; sharp < 2; sharp++) {
		item.miters = sharp;
		CHECK(raster_draw(&scene, SIDE, SIDE, out));
		CHECK(sharp ? pixel(out, SIDE, 6, 6)[2] == 200 : pixel(out, SIDE, 6, 6)[2] < 60);
		CHECK(pixel(out, SIDE, 16, 16)[2] == 0 && pixel(out, SIDE, 5, 5)[2] == 0);
		CHECK(pixel(out, SIDE, 10, 31)[2] == 0 && pixel(out, SIDE, 20, 7)[2] == 200);
	}
	/* A layer shows no more than its part of the box, and half of a pixel that's half in it. */
	Polys part = {&(Poly){(Vec[]){{0, 0}, {20.5, 0}, {20.5, SIDE}, {0, SIDE}}, 4}, 1, 1};
	Layer layer = {.count = 1, .opacity = 1, .clip = &part};
	scene.layers = &layer;
	scene.layer_count = 1;
	CHECK(raster_draw(&scene, SIDE, SIDE, out));
	CHECK(pixel(out, SIDE, 19, 10)[2] == 200 && pixel(out, SIDE, 21, 10)[2] == 0);
	CHECK(pixel(out, SIDE, 20, 10)[2] > 60 && pixel(out, SIDE, 20, 10)[2] < 170);
	free(out);
}

static void glows_and_fades_a_layer_as_one(void) {
	enum { SIDE = 200 };
	uint8_t *out = malloc(SIDE * SIDE * 4);
	Vec p[] = {{80, 80}, {120, 80}, {120, 120}, {80, 120}}, q[] = {{90, 90}, {130, 90}, {130, 110}, {90, 110}};
	Poly a = {p, 4}, b = {q, 4};
	Item items[] = {{.type = I_FILL, .color = RED, .opacity = 1, .shape = one(&a)}, {.type = I_FILL, .color = RED, .opacity = 1, .shape = one(&b)}};
	Layer layer = {.count = 2, .opacity = 0.5};
	Scene scene = scene_of(items, 2, SIDE, SIDE);
	scene.layers = &layer;
	scene.layer_count = 1;
	CHECK(raster_draw(&scene, SIDE, SIDE, out));
	/* No stronger where they overlap. */
	CHECK_NEAR(pixel(out, SIDE, 85, 85)[2], 100, 1);
	CHECK_NEAR(pixel(out, SIDE, 100, 100)[2], 100, 1);
	CHECK(pixel(out, SIDE, 70, 100)[2] == 0);
	layer = (Layer){.count = 2, .opacity = 1, .glow_radius = 40, .glow_strength = 1};
	for (int two = 0; two < 2; two++) {
		/* A blur of 20: half as bright at a long side, and gone some way off. The same with two colours. */
		if (two) items[1].color = (Rgba){200, 30, 8, 255};
		CHECK(raster_draw(&scene, SIDE, SIDE, out));
		CHECK(pixel(out, SIDE, 100, 100)[2] == 200);
		int near = pixel(out, SIDE, 100, 70)[2], far = pixel(out, SIDE, 100, 40)[2];
		CHECK(near > 40 && near < 70 && far > 0 && far < 12 && pixel(out, SIDE, 100, 5)[2] <= 1);
		CHECK_NEAR(pixel(out, SIDE, 100, 70)[2], pixel(out, SIDE, 100, 129)[2], 2);
	}
	free(out);
}

/* Light adds up and ink takes away, a shape or a line at a time, and in a layer all of it as one. */
static void adds_light_and_ink(void) {
	enum { SIDE = 8 };
	const Rgba green = {100, 90, 40, 255};
	Vec p[] = {{0, 0}, {SIDE, 0}, {SIDE, SIDE}, {0, SIDE}}, across[] = {{0, 4}, {SIDE, 4}};
	Poly all = {p, 4};
	Chain chain = {across, 2, false};
	Paint even = {.to = {SIDE, 0}, .stops = (Stop[]){{0, RED}, {1, RED}}, .count = 2};
	uint8_t out[SIDE * SIDE * 4];
	for (int way = 0; way < 4; way++) { /* a fill, one with a paint, a line, and twice in a layer */
		for (int ink = 0; ink < 2; ink++) {
			const enum Blend blend = ink ? BLEND_MULTIPLY : BLEND_ADD;
			Item items[3] = {{.type = I_FILL, .color = green, .opacity = 1, .shape = one(&all)}, {.type = I_FILL, .color = RED, .opacity = 1, .shape = one(&all)}};
			if (way < 3) items[1].blend = blend;
			if (way == 1) items[1].paint = &even;
			if (way == 2) items[1] = (Item){.type = I_LINE, .color = RED, .opacity = 1, .chains = &chain, .chain_count = 1, .width = 20, .blend = blend};
			items[2] = items[1];
			Layer layer = {.first = 1, .count = 2, .opacity = 1, .blend = blend};
			Scene scene = scene_of(items, way == 3 ? 3 : 2, SIDE, SIDE);
			if (way == 3) scene.layers = &layer, scene.layer_count = 1;
			CHECK(raster_draw(&scene, SIDE, SIDE, out));
			const uint8_t *at = pixel(out, SIDE, 4, 4);
			CHECK_NEAR(at[2], ink ? 100 * 200 / 255.0 : 255, 1);
			CHECK_NEAR(at[1], ink ? 90 * 30 / 255.0 : 120, 1);
			CHECK_NEAR(at[0], ink ? 40 * 7 / 255.0 : 47, 1);
			CHECK(at[3] == 255);
		}
	}
}

/* Specks lie on the page and repeat, and a crop's are as many times larger. */
static void draws_grain(void) {
	enum { SIDE = 16 };
	float *strengths = calloc(GRAIN_TILE * GRAIN_TILE, sizeof *strengths);
	for (int i = 0; i < GRAIN_TILE * GRAIN_TILE; i++) strengths[i] = i % 2;
	Vec p[] = {{0, 0}, {SIDE, 0}, {SIDE, SIDE}, {0, SIDE}};
	Poly all = {p, 4};
	uint8_t out[SIDE * SIDE * 4];
	for (int zoom = 1; zoom <= 2; zoom++) {
		Grain grain = {.size = 1, .strengths = strengths, .turned = {zoom, 0}};
		Item item = {.type = I_FILL, .color = WHITE, .opacity = 1, .shape = one(&all), .grain = &grain};
		Scene scene = scene_of(&item, 1, SIDE, SIDE);
		CHECK(raster_draw(&scene, SIDE, SIDE, out));
		if (zoom == 1) CHECK(pixel(out, SIDE, 4, 3)[1] == 0 && pixel(out, SIDE, 5, 9)[1] == 255);
		else CHECK(pixel(out, SIDE, 4, 3)[1] < 80 && pixel(out, SIDE, 6, 9)[1] > 175);
	}
	free(strengths);
}

static void refuses_sizes_out_of_range(void) {
	Pattern p = pattern_random(1);
	uint8_t out[4];
	CHECK(!draw_pattern(&p, 0, 100, out));
	CHECK(!draw_pattern(&p, 100, -1, out));
	CHECK(!draw_pattern(&p, 20000, 100, out));
}

int main(void) {
	fills_by_exact_area();
	clips_what_lies_outside();
	leaves_no_gap_between_cells();
	blends_by_opacity();
	fills_outlines_as_one();
	tapers_and_colours_lines();
	dashes_and_dots_lines();
	fades_a_patch_without_bands();
	ends_lines_as_asked();
	draws_dots_and_specks();
	turns_sharply_and_clips();
	glows_and_fades_a_layer_as_one();
	adds_light_and_ink();
	draws_grain();
	refuses_sizes_out_of_range();
	CHECK_DONE();
}
