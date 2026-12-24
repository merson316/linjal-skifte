/* Weave where no seed takes it: settings at and past their limits, lists as long as they can be, and links that ask
 * for far more than can be drawn. */
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "core/link.h"
#include "core/raster.h"
#include "core/scene.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static char json[40000], link[60000];

/* A weave with settings of the pattern's before its own, and then <one> so many times with commas between, and the rest. */
static enum LinkRead with(const char *settings, const char *before, const char *one, int times, const char *after, Pattern *p) {
	size_t length = (size_t)sprintf(json, "{\"v\":8,\"pattern\":{\"kind\":\"weave\",%s\"weave\":{%s", settings, before);
	for (int i = 0; i < times; i++) {
		length += (size_t)sprintf(json + length, i ? "," : "");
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

/* A number that may go from `low` to `high`, and no further. */
static void check_range(const char *before, const char *name, double low, double high, double off, const char *after) {
	const double tries[] = {low, high, low - off, high + off};
	for (int i = 0; i < 4; i++) {
		char what[300];
		Pattern p;
		sprintf(what, "%s\"%s\":%.10g%s", before, name, tries[i], after);
		CHECK(of(what, &p) == (i < 2 ? LINK_READ : LINK_NOT));
	}
}

static void check_ranges(void) {
	const struct {
		const char *before, *name;
		double low, high, off;
	} numbers[] = {
		{"", "overCount", 1, 16, 1}, {"", "underCount", 1, 16, 1}, {"", "twillStep", 1, 16, 1}, {"", "turnEvery", 1, 64, 1},
		{"", "warpRun", 1, 64, 1}, {"", "weftRun", 1, 64, 1}, {"", "weftScale", 0.2, 5, 0.1}, {"", "endRoundness", 0, 1, 0.1},
		{"", "depth", 0, 1, 0.1}, {"", "depthReach", 0.05, 1, 0.01}, {"", "roundness", 0, 1, 0.1}, {"", "gloss", 0, 1, 0.1},
		{"", "fiberCount", 0, 16, 1}, {"areas", "strandCount", 1, 200, 1}, {"areas", "spacing", 0, 200, 1},
		{"areas", "offset", 0, 200, 1}, {"areas", "overCount", 1, 16, 1}, {"warpStripes", "strandCount", 1, 64, 1},
		{"weftStripes", "colorNumber", 1, 64, 1}, {"warpStripes", "widthScale", 0.2, 8, 0.1}, {"streaks", "share", 0, 1, 0.1},
		{"streaks", "length", 0.5, 80, 0.1}, {"streaks", "spacing", 0.5, 80, 0.1}, {"streaks", "softness", 0, 1, 0.1},
		{"streaks", "speed", -8, 8, 1}, {"shines", "strength", 0, 1, 0.1}, {"shines", "width", 0.05, 2, 0.01},
		{"shines", "angle", -360, 360, 1}, {"shines", "place", 0, 1, 0.1}, {"finishes", "share", 0, 1, 0.1},
		{"finishes", "widthShare", 0.1, 1, 0.01}, {"finishes", "stray", 0, 1, 0.1}, {"finishes", "fiberCount", 0, 16, 1},
	};
	for (size_t i = 0; i < sizeof numbers / sizeof *numbers; i++) {
		char before[60] = "";
		if (*numbers[i].before) sprintf(before, "\"%s\":[{\"id\":\"a\",", numbers[i].before);
		check_range(before, numbers[i].name, numbers[i].low, numbers[i].high, numbers[i].off, *before ? "}]" : "");
	}
}

static void check_lists(void) {
	Pattern p;
	const char *const lists[] = {"areas", "warpStripes", "weftStripes", "streaks", "shines", "finishes"};
	const int mosts[] = {MOST_AREAS, MOST_STRIPES, MOST_STRIPES, MOST_LOTS, MOST_LOTS, MOST_LOTS};
	for (int i = 0; i < 6; i++) {
		char before[40];
		sprintf(before, "\"%s\":[", lists[i]);
		CHECK(with("", before, "{\"id\":\"a%d\"}", mosts[i], "]", &p) == LINK_READ);
		CHECK(with("", before, "{\"id\":\"a%d\"}", mosts[i] + 1, "]", &p) == LINK_NOT);
		CHECK(with("", before, "{\"id\":\"a\"}", 2, "]", &p) == LINK_NOT);
		CHECK(with("", before, "{}", 1, "]", &p) == LINK_NOT);
		CHECK(with("", before, "7", 1, "]", &p) == LINK_NOT);
	}
	CHECK(with("", "\"ownDraft\":[", "\"0101010101010101\"", 16, "]", &p) == LINK_READ && p.weave.draft.own_rows == 16);
	CHECK(with("", "\"ownDraft\":[", "\"01\"", 17, "]", &p) == LINK_NOT);
	const char *const bad[] = {"\"ownDraft\":[]", "\"ownDraft\":[\"\"]", "\"ownDraft\":[\"01010101010101010\"]", "\"ownDraft\":[\"012\"]",
		"\"ownDraft\":[1]", "\"overCount\":1.5", "\"warpOrder\":\"same\"", "\"weftOrder\":\"none\"", "\"tucksUnder\":1",
		"\"areas\":[{\"id\":\"a\",\"style\":\"cane\"}]", "\"areas\":[{\"id\":\"a\",\"shape\":\"round\"}]",
		"\"streaks\":[{\"id\":\"a\",\"colorFrom\":\"first\"}]", "\"finishes\":[{\"id\":\"a\",\"strands\":\"none\"}]",
		"\"warpStripes\":[{\"id\":\"a\",\"finish\":{\"enabled\":true,\"gloss\":2}}]"};
	for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) CHECK(of(bad[i], &p) != LINK_READ);
}

/* A link made of what was read says the same. */
static void check_again(const char *what, char made[LINK_ROOM]) {
	Pattern p;
	static char second[LINK_ROOM];
	CHECK(of(what, &p) == LINK_READ && link_make(&p, 100, 1920, 1080, made));
	CHECK(link_read(made, &p) && link_make(&p, 100, 1920, 1080, second) && strcmp(made, second) == 0);
}

static void check_links(void) {
	static char plain[LINK_ROOM], said[LINK_ROOM], others[LINK_ROOM], none[LINK_ROOM];
	/* Nothing is said of other finishes while they're as they start, but they are once there are some, or none at all. */
	check_again("", plain);
	check_again("\"finishes\":[{\"id\":\"f1\",\"share\":0}]", said);
	check_again("\"finishes\":[{\"id\":\"f1\",\"share\":0.5}]", others);
	check_again("\"finishes\":[]", none);
	CHECK(strcmp(plain, said) == 0 && strcmp(plain, others) != 0 && strcmp(plain, none) != 0);
	Pattern p;
	CHECK(link_read(others, &p) && p.weave.finish_count == 1 && p.weave.finishes[0].share == 0.5);
	CHECK(link_read(none, &p) && p.weave.finish_count == 0);
	check_again("\"streaks\":[],\"shines\":[],\"areas\":[{\"id\":\"a\",\"style\":\"own\",\"ownDraft\":[\"10\"]}],"
		"\"warpStripes\":[{\"id\":\"w\",\"finish\":{\"enabled\":true,\"gloss\":0.25}}]", others);
	CHECK(link_read(others, &p) && p.weave.streaks_count == 0 && p.weave.warp_stripes[0].finish.gloss == 0.25);
	CHECK(p.weave.areas[0].draft.own_rows == 1 && strcmp(p.weave.areas[0].draft.own_draft[0], "10") == 0);
}

/* Drawn small, and all of it: the sanitizers see what goes wrong. */
static void check_drawn(const char *settings, const char *what) {
	static uint8_t pixels[160 * 90 * 4];
	Pattern p;
	CHECK(with(settings, what, "", 0, "", &p) == LINK_READ);
	CHECK(draw_pattern(&p, 160, 90, pixels) && draw_pattern(&p, 1, 1, pixels));
	/* However fine, it's not in more pieces than can be drawn. */
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, &p, 640, 360);
	long stops = 0, chains = 0;
	for (int i = 0; i < scene.count; i++) {
		stops += scene.items[i].paint ? scene.items[i].paint->count : 0;
		chains += scene.items[i].chain_count;
	}
	CHECK(stops < 20000000 && chains < 1000000);
	arena_free(arena);
}

/* What a link can ask the most of at once, each way it can be woven. */
static void check_extremes(void) {
	const char *const deep = "\"depth\":1,\"depthReach\":1,\"gloss\":1,\"roundness\":1,\"endRoundness\":1,\"fiberCount\":16";
	const char *const styles[] = {"twill", "plain", "herringbone", "diamond", "satin", "basket", "cane", "hexagonal", "own"};
	const char *const lines[] = {"solid", "dashed", "dotted"};
	char settings[400], what[2000];
	for (int i = 0; i < 9; i++) {
		sprintf(settings, "\"size\":%d,\"variant\":\"%s\",\"stray\":1,\"cellGap\":%g,\"hasLines\":true,\"lineStyle\":\"%s\",\"colorOffset\":0.37,"
			"\"lineWidth\":%g,", i % 2 ? 1 : 300, styles[i], i % 4 ? 0.4 : 0, lines[i % 3], i % 5 ? 0.6 : 40);
		sprintf(what, "%s,\"weftScale\":%g,\"tucksUnder\":%s", deep, i % 2 ? 0.2 : 5, i % 3 ? "true" : "false");
		check_drawn(settings, what);
	}
	const char *const lists = "\"streaks\":[{\"id\":\"a\",\"share\":1,\"length\":0.5,\"spacing\":0.5,\"softness\":1},"
		"{\"id\":\"b\",\"share\":1,\"length\":0.5,\"spacing\":0.6}],"
		"\"warpStripes\":[{\"id\":\"a\",\"strandCount\":1,\"widthScale\":8},{\"id\":\"b\",\"strandCount\":64,\"widthScale\":0.2}],"
		"\"weftStripes\":[{\"id\":\"a\",\"strandCount\":1,\"widthScale\":8},{\"id\":\"b\",\"strandCount\":64,\"widthScale\":0.2}],"
		"\"areas\":[{\"id\":\"a\",\"style\":\"satin\",\"strandCount\":1,\"spacing\":0,\"shape\":\"checks\"},"
		"{\"id\":\"b\",\"style\":\"own\",\"ownDraft\":[\"1\"],\"shape\":\"diamonds\"}]";
	check_drawn("\"size\":1,\"colors\":[\"#336699\"],\"flowShift\":-0.3,", lists);
	/* Strands that are all on top, or never. */
	check_drawn("\"variant\":\"own\",", "\"ownDraft\":[\"1\"]");
	check_drawn("\"variant\":\"own\",", "\"ownDraft\":[\"0\"],\"tucksUnder\":false");
	check_drawn("\"size\":100000,", deep);
}

/* A line that rounding leaves a hair shorter than its last dash still ends flat. */
static void check_cut_dash(void) {
	static uint8_t pixels[100 * 40 * 4];
	Vec ends[] = {{10, 20}, {69.9999, 20}};
	const Chain chain = {ends, 2, false};
	Item items[] = {{.type = I_LINE, .color = {255, 255, 255, 255}, .opacity = 1, .chains = &chain, .chain_count = 1, .width = 20,
		.dash = 20, .gap = 20, .cap = CAP_BUTT, .cuts_dashes = true}};
	const Scene scene = {.w = 100, .h = 40, .items = items, .count = 1};
	CHECK(raster_draw(&scene, 100, 40, pixels));
	const uint8_t *row = &pixels[20 * 100 * 4];
	CHECK(row[65 * 4] > 250 && row[72 * 4] < 5 && row[35 * 4] < 5);
}

int main(void) {
	check_ranges();
	check_lists();
	check_links();
	check_extremes();
	check_cut_dash();
	CHECK_DONE();
}
