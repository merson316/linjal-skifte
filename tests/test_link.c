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

int main(void) {
	copies_large_shares();
	reads_short_links();
	reads_its_own();
	reads_linjals();
	refuses_others();
	CHECK_DONE();
}
