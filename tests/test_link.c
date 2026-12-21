#include "core/link.h"

#include <stdio.h>
#include <string.h>

#include "check.h"
#include "core/settings.h"

static const char *const LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

/* A link of the text given, as Linjal makes them, with + and / in place of - and _ if asked. */
static void link_of(const char *json, bool usual_letters, char *out) {
	strcpy(out, "https://linjal.app/patterns#");
	size_t at = strlen(out), length = strlen(json);
	for (size_t i = 0; i < length; i += 3) {
		uint32_t bits = (uint32_t)(uint8_t)json[i] << 16;
		if (i + 1 < length) bits |= (uint32_t)(uint8_t)json[i + 1] << 8;
		if (i + 2 < length) bits |= (uint8_t)json[i + 2];
		for (size_t k = 0; k < (length - i > 2 ? 4 : length - i + 1); k++) {
			char c = LETTERS[bits >> (18 - 6 * k) & 63];
			out[at++] = usual_letters && c == '-' ? '+' : usual_letters && c == '_' ? '/' : c;
		}
	}
	out[at] = 0;
}

static void reads_its_own(void) {
	for (uint32_t seed = 0; seed < 600; seed++) {
		Pattern p = pattern_of(seed), q;
		char link[LINK_ROOM], again[LINK_ROOM];
		CHECK(link_make(&p, 100, 1920, 1080, link));
		CHECK(link_read(link, &q));
		CHECK(link_make(&q, 100, 1920, 1080, again) && strcmp(link, again) == 0);
		CHECK(q.kind == p.kind && q.color_count == p.color_count && q.set == SET_LINK && !q.old);
	}
}

static void reads_linjals(void) {
	/* As the page writes them: spaces, padding, other fields, a line colour and a margin. */
	const char *json = "{ \"v\": 1, \"pattern\": {\"kind\": \"scales\", \"size\": 40, \"stray\": 0.2, \"count\": 9,"
		" \"height\": 0.5, \"angle\": -30, \"coloring\": \"palette\", \"gradientShape\": \"radial\","
		" \"hasLines\": true, \"lineWidth\": 2.5, \"lineColor\": \"#ff0000\", \"lineStyle\": \"dotted\","
		" \"colors\": [\"#112233\", \"#AABBCC\", \"#fff\"], \"margin\": 12, \"variant\": \"flat\","
		" \"markShape\": \"star\", \"center\": [0.25, 0.75], \"twist\": 1.5, \"cellGap\": 0,"
		" \"seed\": 1234, \"colorShares\": [], \"shadeStrength\": 0.5, \"later\": {\"a\": [1, {\"b\": null}]}},"
		" \"width\": 1600, \"height\": 900}";
	char link[2048];
	Pattern p;
	for (int usual = 0; usual < 2; usual++) {
		link_of(json, usual, link);
		strcat(link, usual ? "==" : "");
		CHECK(link_read(link, &p));
		CHECK(p.kind == K_SCALES && p.size == 40 && p.count == 9 && p.angle == -30 && p.coloring == C_PALETTE);
		CHECK(p.shape == G_RADIAL && p.has_lines && p.line == L_DOTTED && p.line_width == 2.5);
		CHECK(p.color_count == 3 && p.colors[1].r == 0xaa && p.colors[1].b == 0xcc && p.colors[2].g == 0xff);
		CHECK(p.colors[0].a == 255 && p.variant == V_FLAT && p.mark == M_STAR && p.center_y == 0.75);
		CHECK(p.seed == 1234 && p.share_count == 0 && p.set == SET_LINK);
	}
	/* Only the pattern is needed; what's missing is as Linjal has it at first. */
	link_of("{\"pattern\":{\"kind\":\"flow\",\"colors\":[\"#000000\",\"#ffffff\"]}}", false, link);
	CHECK(link_read(link, &p) && p.kind == K_FLOW && p.color_count == 2 && p.size > 0 && p.count > 0);
	/* Too many colours keep the first. */
	link_of("{\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\",\"#111111\",\"#222222\",\"#333333\","
		"\"#444444\",\"#555555\",\"#666666\"],\"colorShares\":[1,2,3,4,5,6,7]}}", false, link);
	CHECK(link_read(link, &p) && p.color_count == MOST_COLORS && p.colors[4].r == 0x44 && p.share_count == MOST_COLORS);
}

static void refuses_others(void) {
	Pattern p;
	char link[512];
	CHECK(!link_read("https://example.com/patterns#eyJ9", &p));
	CHECK(!link_read("https://linjal.app/patterns", &p));
	CHECK(!link_read("https://linjal.app/patterns#!!!!", &p));
	link_of("{\"pattern\":{\"kind\":\"nothing\",\"colors\":[\"#000000\"]}}", false, link);
	CHECK(!link_read(link, &p));
	link_of("{\"pattern\":{\"kind\":\"flow\",\"colors\":[]}}", false, link);
	CHECK(!link_read(link, &p));
	link_of("{\"pattern\":{\"kind\":\"flow\",\"colors\":[\"#000000\"", false, link);
	CHECK(!link_read(link, &p));
	link_of("[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[[", false, link);
	CHECK(!link_read(link, &p));
	/* With words around it, as when copied from a message. */
	Pattern q = pattern_of(9);
	char made[LINK_ROOM], around[LINK_ROOM + 32];
	CHECK(link_make(&q, 100, 1920, 1080, made));
	snprintf(around, sizeof around, "  %s \r\n", made);
	CHECK(link_read(around, &p) && p.kind == q.kind);
}

static void reads_short_links(void) {
	char id[LINK_SHORT_ID + 1], link[LINK_ROOM];
	CHECK(link_short_id("Look: https://linjal.app/p/ls89MxtxORdg thanks", id) && strcmp(id, "ls89MxtxORdg") == 0);
	CHECK(link_short_id("linjal.app/p/a-_012345678\r\n", id) && strcmp(id, "a-_012345678") == 0);
	CHECK(!link_short_id("https://linjal.app/p/ls89MxtxORd", id));     /* too short */
	CHECK(!link_short_id("https://linjal.app/p/ls89MxtxORdgX", id));   /* too long */
	CHECK(!link_short_id("https://linjal.app/d/ls89MxtxORdg", id));    /* a document */
	CHECK(!link_short_id("https://example.com/p/ls89MxtxORdg", id));
	CHECK(!link_short_id("https://linjal.app/patterns#eyJ9", id));
	/* What Linjal's server answers: the end of the long link. */
	Pattern q = pattern_of(9), p;
	char made[LINK_ROOM], answer[LINK_ROOM + 8];
	CHECK(link_make(&q, 100, 1920, 1080, made));
	snprintf(answer, sizeof answer, "%s\n", strchr(made, '#') + 1);
	CHECK(link_from_short(answer, link, sizeof link) && strcmp(link, made) == 0 && link_read(link, &p) && p.kind == q.kind);
	CHECK(!link_from_short("", link, sizeof link));
	CHECK(!link_from_short("<html>Not found</html>", link, sizeof link));
	CHECK(!link_from_short(strchr(made, '#') + 1, link, 40)); /* no room */
}

static void copies_large_shares(void) {
	/* Shares as a link from Linjal gives them, as large as they go, copied again. */
	char link[LINK_ROOM], again[LINK_ROOM];
	Pattern p;
	link_of("{\"pattern\":{\"kind\":\"scales\",\"colors\":[\"#000000\",\"#111111\",\"#222222\",\"#333333\","
		"\"#444444\"],\"colorShares\":[99.5,99.5,99.5,0.5,49.75]}}", false, link);
	CHECK(link_read(link, &p) && p.share_count == MOST_COLORS && p.shares[0] == 250 && p.shares[3] == 1 &&
		p.shares[4] == 125);
	CHECK(link_make(&p, 100, 1920, 1080, again) && strstr(again, "linjal.app/patterns#"));
	Pattern q;
	CHECK(link_read(again, &q) && q.share_count == MOST_COLORS);
	for (int i = 0; i < MOST_COLORS; i++) CHECK(q.shares[i] == p.shares[i]);
}

/* A link of the JSON given, as Linjal makes them. */
static enum LinkRead read_json(const char *json, Pattern *p) {
	char link[2048];
	link_of(json, false, link);
	return link_read_how(link, p);
}

static void reads_each_version(void) {
	Pattern p;
	/* Version 2's Contours: Bands with lines is version 1's Map, Outlined its Bands with lines. */
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"contours\",\"variant\":\"bands\",\"hasLines\":true,"
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_MAP && !p.has_lines);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"contours\",\"variant\":\"outlined\",\"hasLines\":true,"
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && p.has_lines);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"contours\",\"variant\":\"map\",\"hasLines\":true,"
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_MAP && p.has_lines);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"contours\",\"variant\":\"bands\","
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && !p.has_lines);
	/* Version 1's are as they were. */
	CHECK(read_json("{\"v\":1,\"pattern\":{\"kind\":\"contours\",\"variant\":\"bands\",\"hasLines\":true,"
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && p.has_lines);
	/* Version 3 added two kinds, and settings and a mark shape for them; the others draw as they did. */
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"waves\",\"flowShift\":0,\"colors\":[\"#000000\"]},"
		"\"grid\":{\"kindsAsOf\":3,\"ownTiles\":{}}}", &p) == LINK_READ && p.kind == K_WAVES);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"contours\",\"variant\":\"outlined\","
		"\"colors\":[\"#000000\",\"#ffffff\"]}}", &p) == LINK_READ && p.variant == V_CONTOUR_BANDS && !p.has_lines);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"heatmap\",\"heat\":{\"points\":[]},\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"dither\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":3,\"pattern\":{\"kind\":\"dots\",\"markShape\":\"ring\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	/* A pattern that moves is read as it is when still. */
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\"]},\"motion\":{\"duration\":4,"
		"\"tracks\":[{\"property\":\"angle\",\"keys\":[{\"id\":\"a\",\"time\":0,\"value\":0}]}]}}", &p) == LINK_READ);
	/* Newer than Skifte knows: a version, a kind, a style or another name it hasn't met. */
	CHECK(read_json("{\"v\":4,\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"spirals\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"waves\",\"variant\":\"zigzag\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"waves\",\"lineStyle\":\"wavy\",\"colors\":[\"#000000\"]}}", &p) == LINK_NEWER);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":\"waves\",\"variant\":\"\",\"colors\":[\"#000000\"]}}", &p) == LINK_READ);
	/* Not a link at all. */
	CHECK(read_json("{\"v\":\"two\",\"pattern\":{\"kind\":\"waves\",\"colors\":[\"#000000\"]}}", &p) == LINK_NOT);
	CHECK(read_json("{\"v\":2,\"pattern\":{\"kind\":7,\"colors\":[\"#000000\"]}}", &p) == LINK_NOT);
	CHECK(link_read_how("https://linjal.app/patterns#!!!!", &p) == LINK_NOT);
}

/* Every link Linjal made for the fixtures reads, with nothing taken as newer. */
static void reads_every_fixture(void) {
	FILE *file = fopen("tests/fixtures/link.txt", "r");
	CHECK(file != NULL);
	if (!file) return;
	char line[2048], link[2100];
	int lines = 0;
	while (fgets(line, sizeof line, file)) {
		char *hash = strrchr(line, ' ');
		if (!hash) continue;
		snprintf(link, sizeof link, "https://linjal.app/patterns#%s", hash + 1);
		Pattern p;
		CHECK(link_read_how(link, &p) == LINK_READ);
		lines++;
	}
	fclose(file);
	CHECK(lines == 800);
}

int main(void) {
	reads_each_version();
	reads_every_fixture();
	copies_large_shares();
	reads_short_links();
	reads_its_own();
	reads_linjals();
	refuses_others();
	CHECK_DONE();
}
