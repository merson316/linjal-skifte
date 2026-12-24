/* What a link of Ridgelines can and can't say, and that the most and the least it can say is drawn. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/link.h"
#include "core/raster.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static char json[60000], link[90000];

/* {"v":4,"pattern":{"kind":"ridgelines",<top>"ridgelines":{<before>, <one> so many times, <after>}}} */
static enum LinkRead with(const char *top, const char *before, const char *one, int times, const char *after, Pattern *p) {
	size_t length = (size_t)sprintf(json, "{\"v\":4,\"pattern\":{\"kind\":\"ridgelines\",%s\"ridgelines\":{%s", top, before);
	for (int i = 0; i < times; i++) {
		if (i) json[length++] = ',';
		length += (size_t)sprintf(json + length, one, i);
	}
	length += (size_t)sprintf(json + length, "%s}}}", after);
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

static enum LinkRead of(const char *what, Pattern *p) { return with("", what, "", 0, "", p); }

static bool draws(const Pattern *p, int w, int h) {
	uint8_t *pixels = malloc((size_t)w * h * 4);
	bool drawn = pixels && draw_pattern(p, w, h, pixels);
	free(pixels);
	return drawn;
}

int main(void) {
	static Pattern p, again;
	/* Lists as long as they may be, and longer. */
	const char *const lists[] = {"landforms", "orbs", "peakBands", "lights"};
	const int mosts[] = {MOST_LANDFORMS, MOST_ORBS, MOST_LOTS, MOST_LOTS};
	for (int i = 0; i < 4; i++) {
		char before[40];
		sprintf(before, "\"%s\":[", lists[i]);
		CHECK(with("", before, "{\"id\":\"a%d\"}", mosts[i], "]", &p) == LINK_READ);
		CHECK(draws(&p, 160, 90));
		CHECK(with("", before, "{\"id\":\"a%d\"}", mosts[i] + 1, "]", &p) == LINK_NOT);
		CHECK(with("", before, "{\"id\":\"a\"}", 2, "]", &p) == LINK_NOT);
		CHECK(with("", before, "{}", 1, "]", &p) == LINK_NOT);
		CHECK(with("", before, "", 0, "]", &p) == LINK_READ);
	}
	/* Out of range, not what they should be, or newer than Skifte. */
	const char *const wrong[] = {"\"spread\":1.1", "\"landShift\":-3.1", "\"roomBelow\":-0.5", "\"crossLineCount\":81", "\"crossLineCount\":1.5",
		"\"peakLine\":0", "\"haze\":\"1\"", "\"orbs\":{}", "\"orbs\":[{\"id\":\"a\",\"size\":0}]", "\"orbs\":[{\"id\":\"a\",\"isPlaced\":1}]",
		"\"lights\":null", "\"landforms\":[{\"id\":\"a\",\"height\":-2}]"};
	for (size_t i = 0; i < sizeof wrong / sizeof *wrong; i++) CHECK(of(wrong[i], &p) == LINK_NOT);
	const char *const newer[] = {"\"hiddenLines\":\"half\"", "\"colorsBy\":\"tide\"", "\"landFill\":\"lava\"",
		"\"orbs\":[{\"id\":\"a\",\"style\":\"square\"}]", "\"landforms\":[{\"id\":\"a\",\"shape\":\"cone\"}]"};
	for (size_t i = 0; i < sizeof newer / sizeof *newer; i++) CHECK(of(newer[i], &p) == LINK_NEWER);
	/* A land that says nothing of its landforms has those its style starts with. */
	CHECK(of("", &p) == LINK_READ && p.ridgelines.landform_count == 1 && p.ridgelines.landforms[0].shape == LANDFORM_MOUNTAIN);
	CHECK(with("\"variant\":\"crater\",", "\"landforms\":null", "", 0, "", &p) == LINK_READ && p.ridgelines.landform_count == 1);
	CHECK(p.ridgelines.landforms[0].shape == LANDFORM_CRATER && p.ridgelines.landforms[0].width == 0.588);
	CHECK(with("\"variant\":\"valley\",", "", "", 0, "", &p) == LINK_READ && p.ridgelines.landform_count == 0);
	/* What a link of a seed says is what it was made of. */
	for (uint32_t seed = 0; seed < 200; seed++) {
		p = pattern_random_of(seed, K_RIDGELINES);
		CHECK(link_make(&p, 100, 1920, 1080, link) && link_read_how(link, &again) == LINK_READ);
		CHECK(again.ridgelines.orb_count == p.ridgelines.orb_count && again.ridgelines.landform_count == p.ridgelines.landform_count);
		CHECK_NEAR(again.ridgelines.room_above, p.ridgelines.room_above, 1e-9);
	}
	/* As much as there can be, in every way of drawing it. */
	const char *const fills[] = {"none", "flat", "mist"}, *const hidden[] = {"cut", "covered", "shown"};
	for (int i = 0; i < 18; i++) {
		char after[600];
		sprintf(after, "],\"landFill\":\"%s\",\"hiddenLines\":\"%s\",\"glowStrength\":%d,\"glowReach\":120,\"colorsBy\":\"peaks\",\"depth\":1,"
			"\"winding\":1,\"horizonCurve\":1,\"tremble\":1,\"sharpness\":1,\"roomBeside\":0.45,\"roomAbove\":0.9,\"roomBelow\":0.9,"
			"\"widthGrowth\":6,\"crossLineCount\":80,\"landforms\":[{\"id\":\"99999999999999999999999\",\"height\":-1,\"width\":0.03}]",
			fills[i % 3], hidden[i / 3 % 3], i / 9 * 3);
		CHECK(with("\"size\":4096,\"count\":800,\"stray\":1,\"flowShift\":0.503,\"variant\":\"range\",", "\"orbs\":[",
			"{\"id\":\"o%d\",\"style\":\"lines\",\"fillOpacity\":0.5,\"halo\":1,\"slopeLight\":1}", 12, after, &p) == LINK_READ);
		CHECK(draws(&p, 200, 120));
	}
	/* Suns in the same place, and one all behind another. */
	const char *const styles[] = {"full", "fading", "ring", "lines"};
	for (int i = 0; i < 32; i++) {
		char orbs[300];
		sprintf(orbs, "\"orbs\":[{\"id\":\"a\",\"style\":\"%s\",\"size\":%s},{\"id\":\"b\",\"style\":\"%s\",\"separation\":0}]", styles[i % 4],
			i < 16 ? "0.36" : "0.1", styles[i / 4 % 4]);
		CHECK(of(orbs, &p) == LINK_READ && draws(&p, 160, 90));
	}
	/* As little: one line, one colour, and a picture of a pixel. */
	CHECK(with("\"count\":1,\"size\":1,\"colors\":[\"#336699\"],", "", "", 0, "", &p) == LINK_READ);
	CHECK(draws(&p, 1, 1) && draws(&p, 3000, 2) && draws(&p, 2, 3000));
	CHECK_DONE();
}
