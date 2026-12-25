/* A crop: what a link of one can say, that it's written as it was read, and that every kind is drawn at the ends of it. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/crop.h"
#include "core/kinds.h"
#include "core/link.h"
#include "core/raster.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static char link[LINK_ROOM], other[LINK_ROOM];

static enum LinkRead with(const char *crop, Pattern *p) {
	char json[300];
	size_t length = (size_t)snprintf(json, sizeof json, "{\"v\":17,\"pattern\":{\"kind\":\"waves\",\"seed\":5%s%s}}", crop ? ",\"crop\":" : "", crop ? crop : "");
	size_t at = (size_t)sprintf(link, "https://linjal.app/patterns#");
	for (size_t i = 0; i < length; i += 3) {
		uint32_t bits = (uint32_t)(uint8_t)json[i] << 16;
		if (i + 1 < length) bits |= (uint32_t)(uint8_t)json[i + 1] << 8;
		if (i + 2 < length) bits |= (uint8_t)json[i + 2];
		for (size_t k = 0; k < (length - i > 2 ? 4 : length - i + 1); k++) link[at++] = LETTERS[bits >> (18 - 6 * k) & 63];
	}
	link[at] = 0;
	return link_read_how(link, p);
}

/* What it's drawn as, or nothing if it couldn't be. */
static uint8_t *drawn(const Pattern *p, int w, int h) {
	uint8_t *pixels = malloc((size_t)w * h * 4);
	if (pixels && draw_pattern(p, w, h, pixels)) return pixels;
	free(pixels);
	return NULL;
}

static bool draws(const Pattern *p, int w, int h) {
	uint8_t *pixels = drawn(p, w, h);
	free(pixels);
	return pixels != NULL;
}

int main(void) {
	static Pattern p, again;
	const char *const wrong[] = {"{\"zoom\":0.99}", "{\"zoom\":8.01}", "{\"x\":-0.01}", "{\"x\":1.01}", "{\"y\":-0.01}", "{\"y\":1.01}",
		"{\"zoom\":\"2\"}", "{\"rotation\":\"9\"}", "[]", "2"};
	for (size_t i = 0; i < sizeof wrong / sizeof *wrong; i++) CHECK(with(wrong[i], &p) == LINK_NOT);

	/* A whole one is as none: drawn alike, and not written. */
	CHECK(with(NULL, &p) == LINK_READ && crop_is_whole(&p.crop) && link_make(&p, 100, 1920, 1080, other));
	uint8_t *plain = drawn(&p, 320, 180);
	const char *const whole[] = {"{}", "{\"zoom\":1,\"x\":0,\"y\":1}", "{\"rotation\":-720}"};
	for (size_t i = 0; i < sizeof whole / sizeof *whole; i++) {
		CHECK(with(whole[i], &p) == LINK_READ && crop_is_whole(&p.crop));
		uint8_t *same = drawn(&p, 320, 180);
		CHECK(plain && same && memcmp(plain, same, 320 * 180 * 4) == 0);
		free(same);
		CHECK(link_make(&p, 100, 1920, 1080, link) && strcmp(link, other) == 0);
	}
	free(plain);

	const Crop crops[] = {{1, 0, 1, 45}, {8, 1, 0, -135.5}, {8, 0, 1, 0}, {1, 0.5, 0.5, 90}, {2.5, 0.3, 0.8, 0.001}};
	const int sizes[][2] = {{1, 1}, {2, 300}, {300, 2}, {90, 200}};
	enum { CROPS = sizeof crops / sizeof *crops };
	/* However it's turned, the picture's corners show some of the pattern and nothing from outside it. */
	for (int i = 0; i < CROPS; i++)
		for (int k = 0; k < 4; k++) {
			const double w = sizes[k][0], h = sizes[k][1];
			Cropping to = cropping_of(&crops[i], w, h);
			const double much = to.turned.x * to.turned.x + to.turned.y * to.turned.y;
			for (int corner = 0; corner < 4; corner++) {
				Vec at = {(corner & 1) * w - to.from.x, (corner >> 1) * h - to.from.y};
				Vec from = {(at.x * to.turned.x + at.y * to.turned.y) / much, (at.y * to.turned.x - at.x * to.turned.y) / much};
				CHECK(from.x > -1e-6 && from.y > -1e-6 && from.x < w + 1e-6 && from.y < h + 1e-6);
			}
		}

	/* Each kind, written and read again, and drawn in pictures of any shape. */
	for (int kind = 0; kind < KIND_COUNT; kind++)
		for (int i = 0; i < CROPS; i++) {
			p = pattern_random_of((uint32_t)(kind * 7 + i), (enum Kind)kind);
			p.crop = crops[i];
			CHECK(draws(&p, sizes[i % 4][0], sizes[i % 4][1]) && draws(&p, 160, 90));
			if (!link_make(&p, 100, 1920, 1080, link)) continue; /* some have no link */
			CHECK(link_read_how(link, &again) == LINK_READ && again.crop.zoom == p.crop.zoom && again.crop.rotation == p.crop.rotation);
			CHECK(again.crop.x == p.crop.x && again.crop.y == p.crop.y);
		}

	/* A glow in one, as large as a picture gets. */
	p = pattern_random_of(12, K_DITHER);
	p.dither.glow_strength = 2;
	p.dither.glow_reach = 120;
	p.crop = crops[1];
	CHECK(draws(&p, 7680, 4320) && draws(&p, 1080, 1920));
	CHECK_DONE();
}
