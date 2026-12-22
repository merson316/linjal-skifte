/* What a link can't make Skifte do: read past its lists, or draw for minutes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/link.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static void link_of(const char *json, size_t length, char *out) {
	size_t at = (size_t)sprintf(out, "https://linjal.app/patterns#");
	for (size_t i = 0; i < length; i += 3) {
		uint32_t bits = (uint32_t)(uint8_t)json[i] << 16;
		if (i + 1 < length) bits |= (uint32_t)(uint8_t)json[i + 1] << 8;
		if (i + 2 < length) bits |= (uint8_t)json[i + 2];
		for (size_t k = 0; k < (length - i > 2 ? 4 : length - i + 1); k++) out[at++] = LETTERS[bits >> (18 - 6 * k) & 63];
	}
	out[at] = 0;
}

static char json[40000], link[60000];

/* {"v":3,"pattern":{"kind":<kind>,<before>, then <one> so many times with commas between, <after>}} */
static enum LinkRead with(const char *kind, const char *before, const char *one, int times, const char *after, Pattern *p) {
	size_t at = (size_t)sprintf(json, "{\"v\":3,\"pattern\":{\"kind\":\"%s\",%s", kind, before);
	for (int i = 0; i < times; i++) {
		at += (size_t)sprintf(json + at, i ? "," : "");
		at += (size_t)sprintf(json + at, one, i);
	}
	at += (size_t)sprintf(json + at, "%s}}", after);
	link_of(json, at, link);
	return link_read_how(link, p);
}

static enum LinkRead of(const char *kind, const char *what, Pattern *p) { return with(kind, what, "", 0, "", p); }

int main(void) {
	Pattern p;
	/* Lists with more in them than Skifte has room for. */
	CHECK(with("waves", "\"colors\":[", "\"#0000%02x\"", 40, "]", &p) == LINK_READ && p.color_count == MOST_COLORS && p.colors[11].b == 11);
	CHECK(with("waves", "\"colorShares\":[", "1", 12, "]", &p) == LINK_READ);
	CHECK(with("waves", "\"colorShares\":[", "1", 13, "]", &p) == LINK_NOT);
	CHECK(with("waves", "\"colorShares\":[", "1", 400, "]", &p) == LINK_NOT);
	CHECK(with("waves", "", "\"other%d\":1", 300, "", &p) == LINK_READ && p.kind == K_WAVES);
	const char *const lists[] = {"grounds", "specks", "points", "connections"};
	const int mosts[] = {MOST_LOTS, MOST_LOTS, MOST_HOTSPOTS, MOST_CONNECTIONS};
	for (int i = 0; i < 4; i++) {
		char before[64];
		sprintf(before, "\"heat\":{\"%s\":[", lists[i]);
		const char *one = i == 3 ? "{\"id\":\"c%d\",\"pointIds\":[]}" : "{\"id\":\"a%d\"}";
		CHECK(with("heatmap", before, one, mosts[i], "]}", &p) == LINK_READ);
		CHECK(with("heatmap", before, one, mosts[i] + 1, "]}", &p) == LINK_NOT);
	}
	CHECK(with("heatmap", "\"heat\":{\"points\":[{\"id\":\"p\"}],\"connections\":[{\"id\":\"c\",\"pointIds\":[", "\"p\"", 300, "]}]}", &p) == LINK_READ);
	CHECK(p.heat.connections[0].stop_count == MOST_HOTSPOTS);
	/* Names longer than there's room for. */
	char name[400], what[500];
	memset(name, 'a', 399), name[399] = 0;
	snprintf(what, sizeof what, "\"variant\":\"%s\"", name);
	CHECK(of("waves", what, &p) == LINK_NEWER);
	snprintf(what, sizeof what, "\"%s\":1", name);
	CHECK(of("waves", what, &p) == LINK_READ);
	/* Lists in lists, a text that's too long, and one with a 0 in it. */
	char deep[100] = "\"later\":";
	size_t at = strlen(deep);
	memset(deep + at, '[', 17), memset(deep + at + 17, ']', 17), deep[at + 34] = 0;
	CHECK(of("waves", deep, &p) == LINK_NOT);
	memset(deep + at, '[', 14), memset(deep + at + 14, ']', 14), deep[at + 28] = 0;
	CHECK(of("waves", deep, &p) == LINK_READ);
	CHECK(with("waves", "\"later\":[", "1111111111", 1500, "]", &p) == LINK_OTHER);
	link_of("{\"pattern\":{\"kind\":\"waves\"}}\0", 29, link);
	CHECK(link_read_how(link, &p) == LINK_NOT);
	/* So fine, or so many, that it could take minutes to draw. */
	CHECK(of("triangles", "\"size\":1", &p) == LINK_READ && p.size == 6);
	CHECK(of("dither", "\"size\":1", &p) == LINK_READ && p.size == 1);
	CHECK(of("waves", "\"count\":1000000000", &p) == LINK_READ && p.count == 800);
	CHECK(of("waves", "\"count\":2.5", &p) == LINK_NOT && of("waves", "\"size\":0", &p) == LINK_NOT);
	/* Out of range, or not what they should be. */
	CHECK(of("waves", "\"center\":[0,1]", &p) == LINK_READ && p.center_x == 0 && p.center_y == 1);
	CHECK(of("waves", "\"center\":[-0.1,0.5]", &p) == LINK_NOT && of("waves", "\"center\":[1.1,0.5]", &p) == LINK_NOT);
	CHECK(of("waves", "\"center\":[0.5,-0.1]", &p) == LINK_NOT && of("waves", "\"center\":[0.5,1.1]", &p) == LINK_NOT);
	CHECK(of("waves", "\"colorShares\":[-1]", &p) == LINK_NOT && of("waves", "\"colorShares\":[101]", &p) == LINK_NOT);
	CHECK(of("waves", "\"colors\":[\"#11223344\"]", &p) == LINK_READ && p.colors[0].r == 0x11 && p.colors[0].b == 0x33 && p.colors[0].a == 255);
	CHECK(of("waves", "\"colors\":[\"#12345\"]", &p) == LINK_NOT && of("waves", "\"colors\":[\"#12345g\"]", &p) == LINK_NOT);
	/* All 64 letters, and the two that other programs write otherwise. */
	CHECK(of("waves", "\"later\":\"~~~???~?~?\"", &p) == LINK_READ && strchr(strchr(link, '#'), '-') && strchr(strchr(link, '#'), '_'));
	for (char *c = strchr(link, '#'); *c; c++) *c = *c == '-' ? '+' : *c == '_' ? '/' : *c;
	CHECK(link_read_how(link, &p) == LINK_READ);
	/* Before version 2 a Map without lines had no colour of its own for them. */
	const char *map = "{\"v\":1,\"pattern\":{\"kind\":\"contours\",\"variant\":\"map\",\"lineColor\":\"#ff0000\"}}";
	link_of(map, strlen(map), link);
	CHECK(link_read_how(link, &p) == LINK_READ && !p.finish.has_line_color);
	/* No screen to lay it out for. */
	CHECK(!link_make(&p, 0, 1920, 1080, link) && !link_make(&p, 100, 0, 1080, link) && !link_make(&p, 100, 1920, 0, link));
	CHECK_DONE();
}
