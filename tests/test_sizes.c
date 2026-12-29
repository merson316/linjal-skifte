#include "core/raster.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "check.h"

static void draws_every_kind_at_every_shape(int part) {
	const int sizes[][2] = {{1, 1}, {16, 16}, {1080, 1920}, {300, 1}, {1, 300}, {16384, 64}};
	for (int s = 0; s < 6; s++) {
		int w = sizes[s][0], h = sizes[s][1];
		uint8_t *out = malloc((size_t)w * h * 4), *again = malloc((size_t)w * h * 4);
		for (int kind = part; kind < KIND_COUNT; kind += 2) {
			Pattern p = pattern_random_of(40 + (uint32_t)kind, (enum Kind)kind);
			p.has_lines = !pattern_is_lines(&p) && kind != K_WASH;
			CHECK(draw_pattern(&p, w, h, out));
			if (s == 2) {
				CHECK(draw_pattern(&p, w, h, again));
				CHECK(memcmp(out, again, (size_t)w * h * 4) == 0);
			}
		}
		free(out);
		free(again);
	}
}

static void draws_every_kind_larger_and_smaller(int part) {
	(void)part;
	const int w = 640, h = 360;
	uint8_t *usual = malloc(w * h * 4), *out = malloc(w * h * 4);
	for (int kind = 0; kind < KIND_COUNT; kind++) {
		Pattern p = pattern_random_of(40 + (uint32_t)kind, (enum Kind)kind);
		CHECK(draw_pattern(&p, w, h, usual));
		CHECK(draw_pattern_sized(&p, 100, w, h, out) && memcmp(usual, out, w * h * 4) == 0);
		CHECK(draw_pattern_sized(&p, 50, w, h, out));
		/* These splinters, and this hole's dots, are as many as there may be already. */
		CHECK(kind == K_SPLINTERS || kind == K_BLACK_HOLE || memcmp(usual, out, w * h * 4) != 0);
		CHECK(draw_pattern_sized(&p, 200, w, h, out));
		CHECK(memcmp(usual, out, w * h * 4) != 0);
	}
	Pattern any = pattern_random(1);
	CHECK(!draw_pattern_sized(&any, 0, w, h, out));
	free(usual);
	free(out);
}

/* How far the second picture is from a smaller copy of the first, on average, of 255. */
static double difference(const uint8_t *large, int lw, int lh, const uint8_t *small, int w, int h) {
	double sum = 0;
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++)
			for (int c = 0; c < 3; c++) {
				int total = 0, count = 0;
				for (int v = y * lh / h; v < (y + 1) * lh / h; v++)
					for (int u = x * lw / w; u < (x + 1) * lw / w; u++, count++)
						total += large[(v * lw + u) * 4 + c];
				sum += abs(total / count - small[(y * w + x) * 4 + c]);
			}
	return sum / (w * h * 3);
}

/* A preview has the layout of the screen that it's for, though its shape is a little off. */
static void previews_what_the_screen_will_show(int part) {
	(void)part;
	const int lw = 1280, lh = 800, w = 277, h = 173;
	uint8_t *large = malloc(lw * lh * 4), *small = malloc(w * h * 4);
	/* Laid out for the preview's own shape, the first two come out as other patterns (18 and 75);
	 * small pictures are only rounded differently (up to 7). */
	const uint32_t seeds[] = {89, 99, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
	for (int i = 0; i < 12; i++) {
		uint32_t seed = seeds[i];
		Pattern p = pattern_random(seed);
		CHECK(draw_pattern(&p, lw, lh, large) && draw_preview_of(&p, 100, lw, lh, w, h, small));
		double off = difference(large, lw, lh, small, w, h);
		if (off >= 10) printf("seed %u, kind %d: %.1f\n", seed, p.kind, off);
		CHECK(off < 10);
	}
	free(large);
	free(small);
}

/* In several processes, as it's a lot to draw. */
static pid_t start(void (*test)(int), int part) {
	fflush(stdout);
	pid_t child = fork();
	if (child) return child;
	test(part);
	fflush(stdout);
	_exit(check_failures != 0);
}

int main(void) {
	const pid_t children[] = {start(previews_what_the_screen_will_show, 0),
		start(draws_every_kind_larger_and_smaller, 0), start(draws_every_kind_at_every_shape, 0),
		start(draws_every_kind_at_every_shape, 1)};
	for (int i = 0; i < 4; i++) {
		int status;
		CHECK(waitpid(children[i], &status, 0) == children[i] && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	}
	CHECK_DONE();
}
