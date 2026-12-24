/* What links can ask of One line that the fixtures don't reach: its lists as long as they go, all of it as
 * strong as it goes, boxes of odd shapes, and what isn't one. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/link.h"
#include "core/raster.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static char json[12000], own[8000], link[LINK_ROOM];

/* A link with these settings, and these of One line's own. */
static enum LinkRead read(const char *settings, const char *of_line, Pattern *p) {
	size_t length = (size_t)snprintf(json, sizeof json, "{\"v\":8,\"pattern\":{\"kind\":\"oneLine\",%s\"oneLine\":{%s}}}", settings, of_line);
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

/* Adds a list with one thing in it so many times, each under a name of its own. */
static void add_list(const char *name, int count, const char *one) {
	char *at = own + strlen(own);
	at += sprintf(at, "%s\"%s\":[", own[0] ? "," : "", name);
	for (int i = 0; i < count; i++) at += sprintf(at, "%s{\"id\":\"i%d\"%s}", i ? "," : "", i, one);
	sprintf(at, "]");
}

static enum LinkRead with_list(const char *name, int count, const char *one, Pattern *p) {
	own[0] = 0;
	add_list(name, count, one);
	return read("", own, p);
}

/* Whether all that's drawn is somewhere, and is as wide as something. */
static bool is_sound(const Pattern *p, double w, double h) {
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, p, w, h);
	bool sound = scene.count > 0;
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		for (int k = 0; k < item->shape.n; k++)
			for (int at = 0; at < item->shape.v[k].n; at++) sound &= isfinite(item->shape.v[k].p[at].x) && isfinite(item->shape.v[k].p[at].y);
		for (int k = 0; k < item->chain_count; k++)
			for (int at = 0; at < item->chains[k].n; at++) sound &= isfinite(item->chains[k].p[at].x) && isfinite(item->chains[k].p[at].y);
		if (item->type == I_LINE) sound &= item->width > 0 && item->chain_count > 0;
	}
	for (int i = 0; i < scene.layer_count; i++) sound &= scene.layers[i].first + scene.layers[i].count <= scene.count;
	arena_free(arena);
	return sound;
}

int main(void) {
	Pattern p;
	const struct {
		const char *name;
		int most;
	} lists[] = {{"focuses", MOST_FOCUSES}, {"pulses", MOST_PULSES}, {"companions", MOST_OF_LINE}, {"sways", MOST_OF_LINE},
		{"swells", MOST_OF_LINE}, {"glows", MOST_OF_LINE}, {"endDots", MOST_OF_LINE}};
	for (size_t i = 0; i < sizeof lists / sizeof *lists; i++) {
		CHECK(with_list(lists[i].name, 0, "", &p) == LINK_READ && is_sound(&p, 640, 360));
		CHECK(with_list(lists[i].name, lists[i].most, "", &p) == LINK_READ);
		CHECK(with_list(lists[i].name, lists[i].most + 1, "", &p) == LINK_NOT);
		CHECK(with_list(lists[i].name, 60, "", &p) == LINK_NOT);
		/* Two of one name, none, and one that's too long. */
		sprintf(own, "\"%s\":[{\"id\":\"much-too-long-to-be-a-name\"}]", lists[i].name);
		CHECK(read("", own, &p) == LINK_NOT);
		sprintf(own, "\"%s\":[{\"id\":\"a\"},{\"id\":\"a\"}]", lists[i].name);
		CHECK(read("", own, &p) == LINK_NOT);
		sprintf(own, "\"%s\":[{}]", lists[i].name);
		CHECK(read("", own, &p) == LINK_NOT);
		sprintf(own, "\"%s\":7", lists[i].name);
		CHECK(read("", own, &p) == LINK_NOT);
	}
	CHECK(read("", "\"thickness\":0.96", &p) == LINK_NOT && read("", "\"thickness\":\"wide\"", &p) == LINK_NOT);
	CHECK(read("", "\"colorRuns\":201", &p) == LINK_NOT && read("", "\"inset\":0.41", &p) == LINK_NOT);

	/* Everything at once and as far as it goes, each way the line can go, in boxes of any shape. */
	const char *const ways[] = {"folded", "wander", "switchback", "keys", "spiral"};
	const char *const colorings[] = {"length", "bands", "place", "focus", "single"};
	const char *const styles[] = {"", "\"lineStyle\":\"dashed\",\"dashScale\":0.1,\"gapScale\":0.1,", "\"lineStyle\":\"dotted\",\"lineOpacity\":0.5,"};
	const double boxes[][2] = {{480, 270}, {2000, 9}, {7, 900}, {1, 1}};
	for (int i = 0; i < 5; i++) {
		char settings[400];
		snprintf(settings, sizeof settings, "\"variant\":\"%s\",\"size\":%d,\"count\":800,\"stray\":1,\"seed\":4294967295,\"flowShift\":0.4,"
			"\"fieldShift\":0.3,%s", ways[i], i % 2 ? 6 : 40, styles[i % 3]);
		sprintf(own, "\"roundness\":%d,\"zigzag\":1,\"nib\":1,\"thickness\":0.95,\"colorRuns\":200,\"coloring\":\"%s\"", i % 2, colorings[i]);
		add_list("focuses", MOST_FOCUSES, i % 2 ? ",\"shape\":\"hills\",\"size\":2,\"detail\":3,\"pull\":1,\"swell\":-1" :
			",\"shape\":\"ball\",\"detail\":3,\"pull\":-1,\"swell\":1,\"softness\":1");
		add_list("pulses", MOST_PULSES, ",\"strength\":1,\"count\":200,\"speed\":-8");
		add_list("sways", MOST_OF_LINE, ",\"strength\":1,\"scale\":0.05");
		add_list("swells", MOST_OF_LINE, ",\"strength\":1,\"spacing\":1");
		add_list("glows", MOST_OF_LINE, ",\"strength\":3,\"reach\":120");
		add_list("endDots", MOST_OF_LINE, "");
		add_list("companions", MOST_OF_LINE, i % 2 ? ",\"style\":\"casing\",\"width\":1" : ",\"style\":\"shadow\",\"strength\":0.5");
		CHECK(read(settings, own, &p) == LINK_READ);
		for (int k = 0; k < 4; k++) CHECK(is_sound(&p, boxes[k][0], boxes[k][1]));
	}

	/* A line that's see-through fades as one with its glow and what lies under it, on nothing but the ground. */
	static uint8_t solid[160 * 90 * 4], faded[160 * 90 * 4];
	const char *glowing = "\"coloring\":\"place\",\"glows\":[{\"id\":\"a\",\"strength\":1,\"reach\":20}]";
	CHECK(read("\"colors\":[\"#000000\",\"#ff2bd6\",\"#f9f871\"],", glowing, &p) == LINK_READ && draw_pattern(&p, 160, 90, solid));
	CHECK(read("\"colors\":[\"#000000\",\"#ff2bd6\",\"#f9f871\"],\"lineOpacity\":0.5,", glowing, &p) == LINK_READ && draw_pattern(&p, 160, 90, faded));
	int most = 0;
	for (size_t i = 0; i < sizeof solid; i++)
		if (i % 4 < 3 && abs(solid[i] - 2 * faded[i]) > most) most = abs(solid[i] - 2 * faded[i]);
	CHECK(most <= 3);
	CHECK_DONE();
}
