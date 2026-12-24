/* What links can ask of an Engraving that the fixtures don't reach: its lists as long as they go, everything in them on top of
 * each other and at both ends of its range at once, pictures of odd shapes, and what isn't one. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "core/link.h"
#include "core/raster.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static const char *const STYLES[] = {"spheres", "drapery", "shells", "knots", "rings", "clouds", "sea"};
static const char *const THINGS[] = {"ball", "ring", "shell", "knot", "cloud"};

static char json[12000], own[9000], link[LINK_ROOM];

/* A link with these settings, and these of an Engraving's own. */
static enum LinkRead read(const char *settings, const char *of_it, Pattern *p) {
	size_t length = (size_t)snprintf(json, sizeof json, "{\"v\":13,\"pattern\":{\"kind\":\"engraving\",%s\"engraving\":{%s}}}", settings, of_it);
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

/* Whether all that's drawn is somewhere on the page, or as near it as half a line's width. */
static bool is_sound(const Pattern *p, double w, double h) {
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, p, w, h);
	bool sound = scene.count > 0;
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		for (int k = 0; k < item->shape.n; k++)
			for (int at = 0; at < item->shape.v[k].n; at++) {
				const Vec spot = item->shape.v[k].p[at];
				sound &= spot.x > -2000 && spot.x < w + 2000 && spot.y > -2000 && spot.y < h + 2000;
			}
	}
	arena_free(arena);
	return sound;
}

/* A number from 0 to 1, most often one of the two. */
static uint32_t state = 1;
static double thrown(void) {
	state = state * 1664525u + 1013904223u;
	const double share = (state >> 8) / 16777216.0;
	return share < 0.4 ? 0 : share > 0.6 ? 1 : (share - 0.4) * 5;
}

typedef struct {
	const char *name;
	double least, most;
} Range;

static char *add_numbers(char *at, const Range *ranges, int count) {
	for (int i = 0; i < count; i++) at += sprintf(at, ",\"%s\":%g", ranges[i].name, ranges[i].least + (ranges[i].most - ranges[i].least) * thrown());
	return at;
}

/* Half of the time all of a list is one and the same thing, over and over. */
static char *add_list(char *at, const char *name, int count, const char *const *kinds, const Range *ranges, int numbers) {
	const uint32_t from = state;
	const bool is_alike = thrown() > 0.5;
	at += sprintf(at, ",\"%s\":[", name);
	for (int i = 0; i < count; i++) {
		if (is_alike) state = from + 7;
		at += sprintf(at, "%s{\"id\":\"i%d\"", i ? "," : "", i);
		if (kinds) at += sprintf(at, ",\"kind\":\"%s\"", kinds[(int)(from >> 9) % 5]);
		at = add_numbers(at, ranges, numbers);
		at += sprintf(at, "}");
	}
	return at + sprintf(at, "]");
}

static const Range FORM[] = {{"x", 0, 1}, {"y", 0, 1}, {"size", 0.04, 2}, {"turn", -180, 180}, {"tilt", -80, 80}, {"flatness", 0, 1},
	{"darkness", -1, 1}, {"tone", 0, 1}};
static const Range LIGHT[] = {{"x", -0.5, 1.5}, {"y", -0.5, 1.5}, {"height", 0.05, 3}, {"strength", 0, 2}, {"rayStrength", 0, 1}};
static const Range HATCH[] = {{"angle", -90, 90}, {"spacing", 0.4, 4}, {"weight", 0, 0.9}, {"startsAt", 0, 1}, {"tone", 0, 1},
	{"shiftX", -4, 4}, {"shiftY", -4, 4}};
static const Range FOLD[] = {{"angle", -90, 90}, {"size", 0.03, 2}, {"depth", 0, 2}, {"wander", 0, 1}};
static const Range CUT[] = {{"bend", 0, 1.5}, {"lineStrength", 0.3, 1.8}, {"contrast", 0.3, 2.5}, {"brightness", -1, 1}, {"shadowStrength", 0, 1},
	{"outlineStrength", 0, 3}, {"flicks", 0, 1}, {"handStrength", 0, 1}, {"horizon", 0, 1}};
#define NUMBERS(ranges) ranges, (int)(sizeof ranges / sizeof *ranges)

/* All of it thrown, in lists so long. A link has only so much room, so a full list of things says less of each. */
static enum LinkRead read_thrown(int number, int forms, int others, Pattern *p) {
	char settings[200], *at = own;
	state = (uint32_t)number * 2654435761u;
	at = add_list(at, "forms", forms, THINGS, FORM, forms > 6 ? 3 : 8);
	at = add_list(at, "lights", others, NULL, NUMBERS(LIGHT));
	at = add_list(at, "hatches", others, NULL, NUMBERS(HATCH));
	at = add_list(at, "folds", others, NULL, NUMBERS(FOLD));
	add_numbers(at, NUMBERS(CUT));
	snprintf(settings, sizeof settings, "\"variant\":\"%s\",\"size\":%d,\"seed\":%u,\"flowShift\":%g,\"colors\":[%s],", STYLES[number % 7],
		number % 5 ? 4 + number % 40 : 3000, number % 2 ? 4294967295u : 0, number % 4 / 4.0, number % 3 ? "\"#ffffff\",\"#223344\"" : "\"#112233\",\"#ffeedd\"");
	return read(settings, own + 1, p);
}

static double seconds(void) { return (double)clock() / CLOCKS_PER_SEC; }

int main(int argc, char **argv) {
	Pattern p;
	if (argc > 2) {
		/* Many more, for a while: build/test_engraving from to. */
		for (int number = atoi(argv[1]); number < atoi(argv[2]); number++) {
			const double boxes[][2] = {{1920, 1080}, {300, 2400}, {7, 900}, {1, 1}, {2000, 3}, {0.5, 40}}, from = seconds();
			const double *box = boxes[number % 6];
			CHECK(read_thrown(number, number % 17, number % 7, &p) == LINK_READ && is_sound(&p, box[0], box[1]));
			if (seconds() - from > 5) printf("%d took %.1f s\n", number, seconds() - from);
		}
		CHECK_DONE();
	}
	const struct {
		const char *name;
		int most;
	} lists[] = {{"forms", MOST_ENGRAVED}, {"lights", MOST_LOTS}, {"hatches", MOST_LOTS}, {"folds", MOST_LOTS}};
	for (int i = 0; i < 4; i++) {
		for (int count = 0; count <= lists[i].most + 1; count += count ? 1 : lists[i].most) {
			char *at = own + sprintf(own, "\"%s\":[", lists[i].name);
			for (int k = 0; k < count; k++) at += sprintf(at, "%s{\"id\":\"i%d\"%s}", k ? "," : "", k, i ? "" : ",\"kind\":\"knot\"");
			sprintf(at, "]");
			CHECK(read("", own, &p) == (count > lists[i].most ? LINK_NOT : LINK_READ));
			if (count <= lists[i].most) CHECK(is_sound(&p, 320, 180));
		}
		const char *const refused[] = {"[{\"id\":\"much-too-long-to-be-a-name\"}]", "[{\"id\":\"a\",\"kind\":\"ball\"},{\"id\":\"a\",\"kind\":\"ball\"}]", "[{}]", "7",
			"[{\"id\":\"a\",\"kind\":\"ball\",\"x\":1e999}]"};
		for (int k = 0; k < 5; k++) {
			sprintf(own, "\"%s\":%s", lists[i].name, refused[k]);
			CHECK(read("", own, &p) == LINK_NOT);
		}
	}
	CHECK(read("", "\"bend\":1.51", &p) == LINK_NOT && read("", "\"flicks\":\"many\"", &p) == LINK_NOT);

	/* Everything at once and as far as it goes, in every style and boxes of any shape. */
	const double boxes[][2] = {{320, 180}, {90, 700}, {7, 900}, {1, 1}, {900, 2}};
	for (int number = 0; number < 70; number++)
		CHECK(read_thrown(number, number % 7, number % 7, &p) == LINK_READ && is_sound(&p, boxes[number % 5][0], boxes[number % 5][1]));

	/* Tall ones, 8K, and small as an icon. */
	static uint8_t icon[16 * 16 * 4];
	for (int style = 0; style < 7; style++) {
		char settings[80];
		sprintf(settings, "\"variant\":\"%s\",\"size\":30,", STYLES[style]);
		CHECK(read(settings, "", &p) == LINK_READ && draw_pattern(&p, 16, 16, icon) && is_sound(&p, 200, 4000));
		if (style % 3 == 0) CHECK(is_sound(&p, 7680, 4320));
	}

	/* What would take minutes is cut short: chains on top of each other in the light of all the lights there can be. */
	char *at = own + sprintf(own, "\"forms\":[");
	for (int i = 0; i < MOST_ENGRAVED; i++) at += sprintf(at, "%s{\"id\":\"i%d\",\"kind\":\"ring\",\"links\":9,\"size\":2}", i ? "," : "", i);
	at += sprintf(at, "],\"lights\":[");
	for (int i = 0; i < MOST_LOTS; i++) at += sprintf(at, "%s{\"id\":\"i%d\"}", i ? "," : "", i);
	at += sprintf(at, "],\"hatches\":[");
	for (int i = 0; i < MOST_LOTS; i++) at += sprintf(at, "%s{\"id\":\"i%d\",\"spacing\":0.4,\"startsAt\":0}", i ? "," : "", i);
	sprintf(at, "]");
	const double from = seconds();
	CHECK(read("\"size\":4,", own, &p) == LINK_READ && is_sound(&p, 1920, 1080));
	CHECK(seconds() - from < 90); /* a tenth of it when it isn't checked at every step */
	CHECK_DONE();
}
