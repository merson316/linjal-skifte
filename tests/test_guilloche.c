/* What links can ask of a Guilloche that the fixtures don't reach: its lists as long as they go, all of it as far
 * as it goes, lines that stand still or run far past the picture, and what isn't one. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "core/link.h"
#include "core/oneline_parts.h"
#include "core/raster.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static char json[30000], own[28000], link[LINK_ROOM];

/* A link with these settings, and these of Guilloche's own. */
static enum LinkRead read(const char *settings, const char *of_guilloche, Pattern *p) {
	size_t length = (size_t)snprintf(json, sizeof json, "{\"v\":11,\"pattern\":{\"kind\":\"guilloche\",%s\"guilloche\":{%s}}}", settings, of_guilloche);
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


/* Read, and drawn soundly and in no more than some seconds without the sanitizers, which take ten times as long. */
static bool draws(const char *settings, const char *of_guilloche) {
	static uint8_t pixels[96 * 200 * 4];
	static const double BOXES[][2] = {{1920, 1080}, {1080, 1920}, {7680, 4320}, {4320, 7680}, {2000, 9}, {7, 900}, {1, 1}};
	Pattern p;
	if (read(settings, of_guilloche, &p) != LINK_READ) return false;
	/* Each time others of the boxes: all of them each time takes minutes, and finds no more. */
	static int turn;
	bool sound = true;
	double took = SLOWEST;
	/* GitHub's machines stall now and then, and that counts as time taken: the best of three counts. */
	for (int i = 0; i < 3 && sound && took >= SLOWEST; i++) {
		clock_t start = clock();
		sound = is_sound(&p, BOXES[turn % 7][0], BOXES[turn % 7][1]);
		sound &= draw_pattern(&p, turn % 2 ? 160 : 96, turn % 2 ? 90 : 200, pixels);
		took = (double)(clock() - start) / CLOCKS_PER_SEC;
	}
	turn++;
	if (!sound || took >= SLOWEST) printf("%s, %.1f s: %s%.300s\n", sound ? "sound" : "not sound", took, settings, of_guilloche);
	return sound && took < SLOWEST;
}

/* How many places its lines go by. */
static double places_in(const Pattern *p) {
	Arena *arena = arena_new();
	const Scene scene = scene_make(arena, p, 1920, 1080);
	double count = 0;
	for (int i = 0; i < scene.count; i++)
		for (int k = 0; k < scene.items[i].chain_count; k++) count += scene.items[i].chains[k].n;
	arena_free(arena);
	return count;
}

/* Dashes that rounding has end where they start, or start where the line ends, have no side to be drawn along. */
static bool dashes_well(void) {
	Arena *arena = arena_new();
	const Pattern p = {0};
	bool sound = true;
	for (int i = 1; i < 300; i++) {
		Maker m = {.arena = arena, .p = &p, .w = 1920, .h = 1080};
		Item item = {0};
		const Curve curve = {{{1000, 5}, {1000, 5}, {1000 + i * 0.3, 5}, {1000 + i * 0.3, 5}}};
		const double shares[] = {1, 0.5};
		add_strand(&m, arena, &item, &(Strand){.curves = &curve, .shares = shares, .count = 1, .dash = 0.1, .gap = 0.2}, 2, CAP_ROUND, false);
		sound &= item.shape.n >= i - 1 && item.shape.n <= i + 1;
		for (int k = 0; k < item.shape.n; k++)
			for (int at = 0; at < item.shape.v[k].n; at++) sound &= isfinite(item.shape.v[k].p[at].x) && isfinite(item.shape.v[k].p[at].y);
	}
	arena_free(arena);
	return sound;
}

int main(void) {
	Pattern p;
	CHECK(dashes_well());
	const struct {
		const char *name;
		int most;
	} lists[] = {{"fields", MOST_FIELDS}, {"ribbons", MOST_RIBBONS}, {"rosettes", MOST_ROSETTES}, {"borders", MOST_BORDERS}, {"shines", MOST_LOTS}};
	for (size_t i = 0; i < sizeof lists / sizeof *lists; i++) {
		CHECK(with_list(lists[i].name, 0, "", &p) == LINK_READ && is_sound(&p, 640, 360));
		CHECK(with_list(lists[i].name, lists[i].most, "", &p) == LINK_READ && is_sound(&p, 640, 360));
		CHECK(with_list(lists[i].name, lists[i].most + 1, "", &p) == LINK_NOT);
		sprintf(own, "\"%s\":[{\"id\":\"much-too-long-to-be-a-name\"}]", lists[i].name);
		CHECK(read("", own, &p) == LINK_NOT);
		sprintf(own, "\"%s\":[{\"id\":\"a\"},{\"id\":\"a\"}]", lists[i].name);
		CHECK(read("", own, &p) == LINK_NOT);
		sprintf(own, "\"%s\":7", lists[i].name);
		CHECK(read("", own, &p) == LINK_NOT);
	}
	/* More rings than there's room for is said to be so, not cut short. */
	CHECK(with_list("rosettes", 3, ",\"rings\":[{\"id\":\"1\"},{\"id\":\"2\"},{\"id\":\"3\"},{\"id\":\"4\"},{\"id\":\"5\"},{\"id\":\"6\"},{\"id\":\"7\"},{\"id\":\"8\"},{\"id\":\"9\"}]", &p) == LINK_OTHER);

	static const char *const STYLES[] = {"", "\"lineStyle\":\"dashed\",\"dashScale\":0.1,\"gapScale\":0.1,", "\"lineStyle\":\"dotted\",\"gapScale\":0.1,",
		"\"lineStyle\":\"dashed\",\"lineCap\":\"square\",\"lineDashOffset\":0.37,"};
	static const char *const SIZES[] = {"\"size\":6,\"lineWidth\":0.1,", "\"size\":6,\"lineWidth\":0.4,", "\"size\":1e9,\"lineWidth\":40,", "\"size\":6,\"lineWidth\":40,", "\"size\":1e9,\"lineWidth\":0.4,"};
	/* Places on top of each other, all of them and only at an end, and nearly so. */
	static const char *const RIBBONS_SAID[] = {
		"[{\"id\":\"a\",\"x\":0.5,\"y\":0.5},{\"id\":\"b\",\"x\":0.5,\"y\":0.5}]",
		"[{\"id\":\"a\",\"x\":0.2,\"y\":0.2},{\"id\":\"b\",\"x\":0.2,\"y\":0.2},{\"id\":\"c\",\"x\":0.8,\"y\":0.8}]",
		"[{\"id\":\"a\",\"x\":0.2,\"y\":0.2},{\"id\":\"b\",\"x\":0.8,\"y\":0.8},{\"id\":\"c\",\"x\":0.8,\"y\":0.80000001}]",
		"[{\"id\":\"a\",\"x\":0.5,\"y\":0.5},{\"id\":\"b\",\"x\":0.500000001,\"y\":0.5}]",
		"[{\"id\":\"a\",\"x\":0.2,\"y\":0.2},{\"id\":\"b\",\"x\":0.8,\"y\":0.2},{\"id\":\"c\",\"x\":0.2,\"y\":0.2}]",
		/* It stands still at its start: the second of its places is where a line that sets off at no speed goes by. */
		"[{\"id\":\"a\",\"x\":0.2,\"y\":0.2},{\"id\":\"b\",\"x\":0.3,\"y\":0.3},{\"id\":\"c\",\"x\":0.8,\"y\":0.8000001}]",
		"[{\"id\":\"a\",\"x\":-1,\"y\":-1},{\"id\":\"b\",\"x\":2,\"y\":2},{\"id\":\"c\",\"x\":-1,\"y\":2},{\"id\":\"d\",\"x\":2,\"y\":-1}]"};
	char settings[300];
	for (int i = 0; i < 7; i++)
		for (int k = 0; k < 4; k++) {
			snprintf(settings, sizeof settings, "%s%s\"flowShift\":0.4,", STYLES[k], SIZES[(i + k) % 5]);
			sprintf(own, "\"swell\":%d,\"ribbons\":[{\"id\":\"a\",\"loop\":1,\"design\":\"%s\",\"width\":%s,\"points\":%s}]", k > 0, i % 2 ? "loops" : "chain",
				i % 3 ? "0.3" : "1", RIBBONS_SAID[i]);
			CHECK(draws(settings, own));
			if ((i + k) % 2) continue;
			/* Rays that go on past its end, since that's as fast as they go. */
			sprintf(own, "\"swell\":1,\"ribbons\":[{\"id\":\"a\",\"points\":%s,\"rings\":[{\"id\":\"a\",\"pace\":12,\"weaves\":[{\"id\":\"a\",\"kind\":\"rays\",\"depth\":20},"
				"{\"id\":\"b\",\"loop\":1,\"waveCount\":1},{\"id\":\"c\",\"kind\":\"courses\",\"depth\":20,\"waveCount\":600}]}]}]", RIBBONS_SAID[i]);
			CHECK(draws(settings, own));
		}
	/* Every part as far as it goes. */
	static const char *const PARTS[] = {
		"\"rosettes\",24,\"size\":4,\"stretch\":4,\"petalCount\":72,\"petalDepth\":2,\"hole\":0.9",
		"\"borders\",6,\"width\":1,\"waveLength\":0.2,\"cornerRoundness\":1,\"clearsOutside\":true",
		"\"fields\",6,\"waveLength\":0.01,\"depth\":3,\"angle\":45", "\"ribbons\",16,\"width\":1,\"waveLength\":0.2"};
	static const char *const NAMES[] = {"rosettes", "borders", "fields", "ribbons"}, *const DESIGNED[] = {"petals", "chain", "moire", "loops"};
	const int MOSTS[] = {MOST_ROSETTES, MOST_BORDERS, MOST_FIELDS, MOST_RIBBONS};
	for (int i = 0; i < 4; i++)
		for (int k = 0; k < 4; k++) {
			char one[400];
			snprintf(settings, sizeof settings, "%s%s", STYLES[k], SIZES[(i + k + 1) % 5]);
			snprintf(one, sizeof one, ",\"design\":\"%s\",\"density\":4,\"loop\":1,\"lineScale\":%s,\"coloring\":\"%s\"%s", DESIGNED[i], k % 2 ? "0.2" : "8",
				k % 2 ? "outward" : "strands", strchr(strchr(PARTS[i], ',') + 1, ','));
			sprintf(own, "\"swell\":1,\"relief\":2");
			add_list(NAMES[i], MOSTS[i], one);
			CHECK(draws(settings, own));
		}
	/* And rings that no design makes: as many waves as there may be, as deep. */
	static const char *const KINDS_OF[] = {"strands", "courses", "rays"};
	for (int i = 0; i < 4; i++)
		for (int k = i; k < 12; k += 5) {
			char one[2400], *at = one;
			at += sprintf(at, "%s,\"rings\":[{\"id\":\"a\"", i == 0 ? ",\"size\":4" : i == 2 ? "" : ",\"width\":1");
			for (int side = 0; side < 2; side++) {
				at += sprintf(at, ",\"%s\":{\"at\":%d,\"waves\":[", side ? "outer" : "inner", side);
				for (int n = 0; n < (k % 4 > 1 ? 6 : 0); n++)
					at += sprintf(at, "%s{\"id\":\"%d\",\"count\":%d,\"depth\":%s1,\"tip\":%d}", n ? "," : "", n, 400 - (k > 5 ? n : 0), side ? "" : "-", n % 3 - 1);
				at += sprintf(at, "]}");
			}
			at += sprintf(at, ",\"weaves\":[");
			for (int n = 0; n < 5; n++)
				at += sprintf(at, "%s{\"id\":\"%d\",\"kind\":\"%s\",\"waveCount\":%d,\"depth\":20,\"density\":%s,\"step\":0.01,\"loop\":1}", n ? "," : "", n, KINDS_OF[k % 3],
					k % 4 == 3 ? 1 : 600 - n, k > 5 ? "6" : "0.05");
			sprintf(at, "]}]");
			snprintf(settings, sizeof settings, "%s%s\"flowShift\":0.3,", STYLES[(k + i) % 4], SIZES[(k + i / 2) % 5]);
			sprintf(own, "\"swell\":%d,\"relief\":2", k % 2);
			add_list(NAMES[i], MOSTS[i] < 6 ? MOSTS[i] : 6, one);
			CHECK(draws(settings, own));
		}
	/* The heaviest there is, seen as near as can be: curves are cut finer then, and all of it is there twice, but no more is made of it. */
	static const char *const CROPS[] = {"", "\"crop\":{\"rotation\":180},", "\"crop\":{\"zoom\":8,\"rotation\":30},"};
	own[0] = 0;
	add_list("fields", MOST_FIELDS, ",\"design\":\"moire\",\"density\":4,\"loop\":1,\"lineScale\":8,\"waveLength\":0.01,\"depth\":3,\"angle\":45");
	for (int i = 0; i < 3; i++) {
		snprintf(settings, sizeof settings, "%s%s", CROPS[i], "\"size\":6,\"lineWidth\":0.4,");
		CHECK(draws(settings, own));
		CHECK(read(settings, own, &p) == LINK_READ);
		const double places = places_in(&p);
		CHECK(places > 1e6 && places * (i ? 2 : 1) < 8.6e6);
	}
	CHECK_DONE();
}
