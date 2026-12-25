/* What links can ask of Scanlines that the fixtures don't reach: every setting at its ends and all at once, in boxes of
 * odd shapes, how pills are drawn and blended, and how colours that weren't made for it are taken. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "core/kinds.h"
#include "core/link.h"
#include "core/raster.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static char json[16000], own[12000], link[LINK_ROOM];

/* A link with these settings, and these of Scanlines' own. */
static enum LinkRead read(const char *settings, const char *of_screen, Pattern *p) {
	size_t length = (size_t)snprintf(json, sizeof json, "{\"v\":11,\"pattern\":{\"kind\":\"scanlines\",%s\"scanlines\":{%s}}}", settings, of_screen);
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

/* Whether all its strokes are somewhere near the box and of a size that can be drawn, and no more than there may be. */
static bool is_sound(const Pattern *p, double w, double h) {
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, p, w, h);
	bool sound = scene.count > 0;
	int strokes = 0;
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		if (item->type != I_DOTS) continue;
		sound &= item->mark == M_PILL && item->size >= 0.5 && item->size <= 200 && item->stretch >= 0.1 && item->stretch <= 400;
		for (int k = 0; k < item->spot_count; k++)
			sound &= fabs(item->spots[k].x - w / 2) < w + 1000 && fabs(item->spots[k].y - h / 2) < h + 1000;
		strokes += item->spot_count;
	}
	arena_free(arena);
	return sound && strokes <= 4 * 105000; /* in three layers, and a halo */
}

static void lists_have_their_ends(void) {
	const struct {
		const char *name;
		int most;
	} lists[] = {{"pictures", MOST_SHOWN}, {"strokes", MOST_OF_SCREEN}, {"bands", MOST_OF_SCREEN}, {"faults", MOST_OF_SCREEN},
		{"ghosts", MOST_OF_SCREEN}};
	Pattern p;
	for (size_t i = 0; i < sizeof lists / sizeof *lists; i++) {
		const int counts[] = {0, lists[i].most, lists[i].most + 1, 60};
		for (int k = 0; k < 4; k++) {
			own[0] = 0;
			add_list(lists[i].name, counts[k], "");
			CHECK(read("\"size\":60,", own, &p) == (k < 2 ? LINK_READ : LINK_NOT));
			if (k < 2) CHECK(is_sound(&p, 640, 360));
		}
		const char *const wrong[] = {"[{\"id\":\"much-too-long-to-be-a-name\"}]", "[{\"id\":\"a\"},{\"id\":\"a\"}]", "[{}]", "7"};
		for (int k = 0; k < 4; k++) {
			sprintf(own, "\"%s\":%s", lists[i].name, wrong[k]);
			CHECK(read("", own, &p) == LINK_NOT);
		}
	}
}

/* What's written of a screen reads as the same again. */
static void links_come_back(void) {
	Pattern p, again;
	char made[LINK_ROOM];
	strcpy(own, "\"dealsPictures\":false,\"strokeLayout\":\"over\",\"rollShift\":-3.5,\"lightSteps\":5");
	add_list("pictures", 3, ",\"picture\":\"letter\",\"letter\":\"Q\",\"inks\":[2,8,1],\"addsLight\":true,\"pace\":-2,\"x\":0.123");
	add_list("strokes", 2, ",\"color\":\"#0a0b0c\",\"drop\":-0.25");
	add_list("bands", 1, ",\"isPlaced\":true");
	add_list("faults", 2, ",\"lostStroke\":3");
	add_list("ghosts", 0, "");
	CHECK(read("\"variant\":\"rolling\",\"colors\":[\"#000000\",\"#ff2bd6\"],", own, &p) == LINK_READ);
	CHECK(p.scanlines.ghost_count == 0 && p.scanlines.pictures[2].inks[1] == 8 && p.scanlines.pictures[2].letter == 'Q');
	CHECK(link_make(&p, 100, 1920, 1080, made) && link_read_how(made, &again) == LINK_READ);
	CHECK(memcmp(&p.scanlines, &again.scanlines, sizeof p.scanlines) == 0);
}

/* Every picture as large, as many and as thick as it can be, and as small, few and thin. */
static void every_picture_at_its_ends(void) {
	const char *const pictures[] = {"sun", "moon", "ball", "ring", "globe", "cross", "polygon", "star", "heart", "letter", "spiral",
		"tunnel", "boxes", "floor", "hills", "trace", "waves", "ramp", "bars", "slashes", "stars", "clock", "grid"};
	const char *const ends[] = {"\"size\":4,\"stretch\":10,\"count\":40,\"thickness\":1,\"angle\":360,\"pace\":8,\"strength\":1.5,\"fade\":1",
		"\"size\":0.02,\"stretch\":0.1,\"count\":1,\"thickness\":0,\"angle\":-360,\"pace\":-8,\"strength\":-1,\"fade\":-1",
		"\"x\":0,\"y\":1,\"size\":4,\"stretch\":0.1,\"count\":40,\"thickness\":0,\"angle\":90",
		"\"x\":1,\"y\":0,\"size\":0.02,\"stretch\":10,\"count\":1,\"thickness\":1,\"angle\":-90"};
	const double boxes[][2] = {{480, 270}, {270, 480}, {2000, 9}, {7, 900}, {1, 1}};
	Pattern p;
	for (size_t i = 0; i < sizeof pictures / sizeof *pictures; i++)
		for (int k = 0; k < 4; k++) {
			char one[400];
			snprintf(one, sizeof one, ",\"picture\":\"%s\",\"letter\":\"%c\",%s", pictures[i], "W1I8"[k], ends[k]);
			sprintf(own, "\"dealsPictures\":false,\"pixelWidth\":%s,\"strokeLayout\":\"%s\"", k % 2 ? "0" : "12", k < 2 ? "over" : "beside");
			add_list("pictures", 2, one);
			CHECK(read("\"size\":40,\"flowShift\":-99.7,\"seed\":4294967295,", own, &p) == LINK_READ);
			for (int b = 0; b < 5; b++) CHECK(is_sound(&p, boxes[b][0], boxes[b][1]));
		}
}

/* All of it at once and as far as it goes, in strokes as fine as they come. */
static void everything_at_once(void) {
	Pattern p;
	uint8_t *out = malloc((size_t)1920 * 1080 * 4);
	for (int i = 0; i < 4; i++) {
		sprintf(own, "\"dealsPictures\":false,\"cellWidth\":%s,\"strokeLayout\":\"%s\",\"stagger\":1,\"strokeWidth\":2,\"strokeLength\":1.6,"
			"\"swell\":0,\"halo\":1,\"screenGlow\":1,\"brightness\":1,\"lightSteps\":16,\"softness\":6,\"bulge\":1,\"edgeFade\":1,"
			"\"noiseStrength\":1,\"flickerStrength\":1,\"rollShift\":-100,\"faultShift\":100,\"flickerShift\":99.99", i % 2 ? "1.5" : "0.12",
			i < 2 ? "beside" : "over");
		add_list("pictures", MOST_SHOWN, ",\"picture\":\"boxes\",\"count\":40,\"size\":4,\"color\":\"#ff8040\"");
		add_list("strokes", MOST_OF_SCREEN, ",\"width\":2,\"drop\":-1,\"strength\":1.5");
		add_list("bands", MOST_OF_SCREEN, ",\"height\":0.02,\"strength\":1,\"pace\":-8");
		add_list("faults", MOST_OF_SCREEN, ",\"height\":1,\"slide\":-1,\"tear\":1,\"lostStroke\":8");
		add_list("ghosts", MOST_OF_SCREEN, ",\"x\":-1,\"y\":1,\"lag\":1,\"strength\":1");
		CHECK(read(i % 2 ? "\"size\":400," : "\"size\":4,", own, &p) == LINK_READ);
		const clock_t start = clock();
		CHECK(is_sound(&p, 480, 270) && is_sound(&p, 300, 1) && is_sound(&p, 1, 300));
		CHECK(draw_pattern(&p, 1920, 1080, out));
		CHECK((clock() - start) / CLOCKS_PER_SEC < 60); /* with all the checks a test is built with */
	}
	/* And as a random one is, from the smallest box to the largest. */
	for (uint32_t seed = 1; seed <= 6; seed++) {
		p = pattern_random_of(seed, K_SCANLINES);
		CHECK(is_sound(&p, 7680, 4320) && is_sound(&p, 1080, 1920) && is_sound(&p, 64, 16384) && is_sound(&p, 1, 1));
	}
	free(out);
	out = malloc((size_t)7680 * 4320 * 4);
	CHECK(draw_pattern(&p, 7680, 4320, out));
	free(out);
}

/* A pill as wide and as tall as it's to be, laid over what's there, adding to it or taking from it. */
static void pills_are_drawn(void) {
	uint8_t out[40 * 40 * 4];
	const uint8_t wanted[] = {200, 211, 39}; /* over: 200; screen: 50 + 200 - 50 * 200 / 255; multiply: 50 * 200 / 255 */
	const Vec spots[] = {{20, 20}, {20, 20}, {-3, 20}, {43, 20}, {20, -500}};
	for (int blend = BLEND_OVER; blend <= BLEND_MULTIPLY; blend++) {
		Item item = {.type = I_DOTS, .color = {200, 200, 200, 255}, .opacity = 1, .mark = M_PILL, .size = 10, .stretch = 2.4,
			.blend = (enum Blend)blend, .spots = spots, .spot_count = 5};
		const Scene scene = {.w = 40, .h = 40, .background = {50, 50, 50, 255}, .items = &item, .count = 1};
		CHECK(raster_draw(&scene, 40, 40, out));
		CHECK(abs(out[(20 * 40 + 20) * 4] - wanted[blend]) <= 1);
		CHECK(out[(20 * 40 + 13) * 4] == 50 && out[(6 * 40 + 20) * 4] == 50 && out[(8 * 40 + 24) * 4] == 50);
		CHECK(out[(20 * 40 + 16) * 4] != 50 && out[(10 * 40 + 20) * 4] != 50 && out[(20 * 40) * 4] != 50 && out[(20 * 40 + 39) * 4] != 50);
	}
}

/* Over the right edge, where a row's last block may end just short of it: each row is as in a wider picture. */
static void pills_cross_the_edge(void) {
	enum { H = 128, MOST = 194 };
	static uint8_t out[MOST * H * 4], wide[(MOST + 40) * H * 4];
	for (int w = 61; w <= MOST; w++) {
		const Vec spots[] = {{w - 1, 3}, {w - 1, 30}, {w + 1, 64}, {w, 100}, {w - 2, H - 1}};
		Item item = {.type = I_DOTS, .color = {200, 200, 200, 255}, .opacity = 1, .mark = M_PILL, .size = 10, .stretch = 2.4,
			.spots = spots, .spot_count = 5};
		const Scene scene = {.w = w, .h = H, .background = {50, 50, 50, 255}, .items = &item, .count = 1};
		Scene wider = scene;
		wider.w = w + 40;
		CHECK(raster_draw(&scene, w, H, out) && raster_draw(&wider, w + 40, H, wide));
		int differ = 0;
		for (int y = 0; y < H; y++)
			for (int x = 0; x < w; x++) differ += abs(out[(y * w + x) * 4] - wide[(y * (w + 40) + x) * 4]) > 1;
		CHECK(!differ);
	}
}

static Rgba grey(int light) { return (Rgba){(uint8_t)light, (uint8_t)light, (uint8_t)light, 255}; }

/* The brightest of a set is its light, and the dimmest hangs under that. */
static void takes_colors_in_order(void) {
	Pattern p = {.colors = {grey(10), grey(90), grey(20), grey(250), grey(150)}, .color_count = 5};
	const int wanted[] = {10, 250, 20, 90, 150};
	for (int again = 0; again < 2; again++) {
		scanlines_take_colors(&p);
		for (int i = 0; i < 5; i++) CHECK(p.colors[i].r == wanted[i]);
	}
	Pattern light = {.colors = {grey(255), grey(238), grey(17)}, .color_count = 3}, one = {.colors = {grey(7)}, .color_count = 1};
	scanlines_take_colors(&light);
	CHECK(light.colors[1].r == 17 && light.colors[2].r == 238);
	scanlines_take_colors(&one);
	CHECK(one.colors[0].r == 7);
}

int main(void) {
	lists_have_their_ends();
	links_come_back();
	every_picture_at_its_ends();
	everything_at_once();
	pills_are_drawn();
	pills_cross_the_edge();
	takes_colors_in_order();
	CHECK_DONE();
}
