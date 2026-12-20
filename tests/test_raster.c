#include "core/raster.h"

#include <stdlib.h>

#include "check.h"

static const Rgba WHITE = {255, 255, 255, 255}, BLACK = {0, 0, 0, 255}, RED = {200, 30, 7, 255};

static uint8_t *pixel(uint8_t *pixels, int width, int x, int y) {
	return &pixels[(y * width + x) * 4];
}

static Scene scene_of(Item *items, int count, double w, double h) {
	return (Scene){w, h, BLACK, items, count};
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
	draws_line((Item){.width = 4, .round_cap = true}, out);
	CHECK(pixel(out, 100, 50, 5)[0] == 255 && pixel(out, 100, 50, 2)[0] == 0);
	CHECK(pixel(out, 100, 50, 3)[0] == 255 && pixel(out, 100, 50, 7)[0] == 0);
	draws_line((Item){.width = 2, .dash = 8, .gap = 6}, out);
	CHECK(pixel(out, 100, 4, 5)[0] == 255 && pixel(out, 100, 10, 5)[0] == 0);
	CHECK(pixel(out, 100, 18, 5)[0] == 255 && pixel(out, 100, 24, 5)[0] == 0);
	draws_line((Item){.width = 6, .dash = 0.01, .gap = 15, .round_cap = true}, out);
	CHECK(pixel(out, 100, 15, 5)[0] == 255 && pixel(out, 100, 22, 5)[0] == 0);
	CHECK(pixel(out, 100, 17, 5)[0] > 200 && pixel(out, 100, 19, 5)[0] == 0);
	/* Round: its corner is empty where a square's would be full. */
	CHECK(pixel(out, 100, 17, 2)[0] < 100 && pixel(out, 100, 15, 2)[0] > 150);
	free(out);
}

static void tapers_and_colours_lines(void) {
	uint8_t *out = malloc(100 * 10 * 4);
	draws_line((Item){.width = 6, .tapers = true, .round_cap = true}, out);
	CHECK(pixel(out, 100, 50, 3)[0] == 255 && pixel(out, 100, 10, 3)[0] == 0);
	CHECK(pixel(out, 100, 90, 3)[0] == 0 && pixel(out, 100, 25, 5)[0] == 255);
	/* Drawn once, however many pieces it's in. */
	draws_line((Item){.width = 4, .opacity = 0.5, .dash = 3, .gap = 0.5, .round_cap = true}, out);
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
	refuses_sizes_out_of_range();
	CHECK_DONE();
}
