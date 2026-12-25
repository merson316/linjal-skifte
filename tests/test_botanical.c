/* What links can ask of Botanical that the fixtures don't reach: its lists as long as they go, all of it as strong as it goes,
 * boxes of odd shapes, and plants in the colours of any set. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "core/link.h"
#include "core/raster.h"
#include "core/settings.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static char json[24000], own[20000], link[LINK_ROOM];
static Pattern p;

/* A link with these settings, and what's in `own` of Botanical's. */
static enum LinkRead read(const char *settings) {
	size_t length = (size_t)snprintf(json, sizeof json, "{\"v\":15,\"pattern\":{\"kind\":\"botanical\",%s\"botanical\":{%s}}}", settings, own);
	size_t at = (size_t)sprintf(link, "https://linjal.app/patterns#");
	if (length >= sizeof json || length * 4 / 3 + at + 4 > sizeof link) return LINK_NOT;
	for (size_t i = 0; i < length; i += 3) {
		uint32_t bits = (uint32_t)(uint8_t)json[i] << 16;
		if (i + 1 < length) bits |= (uint32_t)(uint8_t)json[i + 1] << 8;
		if (i + 2 < length) bits |= (uint8_t)json[i + 2];
		for (size_t k = 0; k < (length - i > 2 ? 4 : length - i + 1); k++) link[at++] = LETTERS[bits >> (18 - 6 * k) & 63];
	}
	link[at] = 0;
	return link_read_how(link, &p);
}

/* Adds a list of so many things alike, each under a name of its own. */
static void add_list(const char *name, int count, const char *one) {
	char *at = own + strlen(own);
	if (at > own && at[-1] != '{' && at[-1] != ',') *at++ = ',';
	at += sprintf(at, "\"%s\":[", name);
	for (int i = 0; i < count; i++) at += sprintf(at, "%s{\"id\":\"i%d\"%s}", i ? "," : "", i, one);
	sprintf(at, "]");
}

/* Whether all that's drawn is somewhere, is as wide as something, and took no more than so many seconds. */
static bool is_sound(double w, double h) {
	const clock_t from = clock();
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, &p, w, h);
	bool sound = scene.count > 0;
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		for (int k = 0; k < item->shape.n; k++)
			for (int at = 0; at < item->shape.v[k].n; at++) sound &= isfinite(item->shape.v[k].p[at].x) && isfinite(item->shape.v[k].p[at].y);
		for (int k = 0; k < item->chain_count; k++)
			for (int at = 0; at < item->chains[k].n; at++) sound &= isfinite(item->chains[k].p[at].x) && isfinite(item->chains[k].p[at].y);
		if (item->type == I_LINE) sound &= item->width > 0 && item->chain_count > 0;
	}
	arena_free(arena);
	const double took = (double)(clock() - from) / CLOCKS_PER_SEC;
	if (took > SLOWEST) printf("%s, %g by %g, %g s\n", KINDS[p.kind].variants[p.variant], w, h, took);
	return sound && took <= SLOWEST;
}

int main(void) {
	const char *const styles[] = {"trailing", "foliage", "climbing", "scattered", "meadow", "wreath", "border", "pressed"};
	/* What a plant can have, at the least each goes to and at the most. */
	const char *const leaves[] = {",\"share\":0,\"form\":\"palm\",\"sizeScale\":0.1,\"width\":0.04,\"belly\":0.12,\"tip\":0,\"partCount\":2,\"arch\":-1",
		",\"form\":\"frond\",\"sizeScale\":4,\"width\":1.2,\"belly\":0.88,\"tip\":1,\"partCount\":24,\"cutDepth\":1,\"sharpness\":1,\"arch\":1,\"fold\":1",
		",\"form\":\"lobed\",\"width\":1.2,\"partCount\":24,\"cutDepth\":1,\"sharpness\":0,\"teeth\":1,\"fold\":1"};
	const char *const flowers[] = {",\"share\":0,\"sizeScale\":0.1,\"tilt\":0,\"cup\":0,\"closedShare\":0,\"heartSize\":0,\"stamenCount\":0",
		",\"share\":1,\"sizeScale\":4,\"tilt\":1,\"cup\":1,\"closedShare\":0,\"heartSize\":0.8,\"stamenCount\":40",
		",\"share\":1,\"form\":\"umbel\",\"closedShare\":1"};
	const char *const petals[] = {",\"petalCount\":3,\"reach\":0.1,\"width\":0.2", ",\"form\":\"frilled\",\"petalCount\":40,\"reach\":1.5,\"width\":1.7,\"footReach\":1",
		",\"form\":\"narrow\",\"petalCount\":40"};
	const char *const berries[] = {",\"share\":0,\"sizeScale\":0.1,\"berryCount\":1", ",\"share\":1,\"form\":\"seed\",\"sizeScale\":4,\"berryCount\":24", ",\"form\":\"bud\""};
	const char *const tendrils[] = {",\"share\":0,\"sizeScale\":0.1,\"turns\":0.25", ",\"share\":1,\"sizeScale\":4,\"turns\":4", ""};
	const char *const stems[] = {",\"share\":0,\"leafSpacing\":3,\"leafAngle\":5,\"arch\":0,\"stemThickness\":0.1",
		",\"share\":3,\"leafOrder\":\"whorled\",\"leafSpacing\":0.08,\"leafAngle\":120,\"arch\":1,\"stemThickness\":4", ",\"leafOrder\":\"opposite\""};
	const char *const gardens[] = {"\"fullness\":0,\"overlap\":0,\"detail\":0,\"drawing\":\"flat\"", "\"fullness\":1,\"overlap\":1,\"detail\":1,\"breeze\":1",
		"\"fullness\":1,\"overlap\":1,\"detail\":1,\"drawing\":\"line\",\"breeze\":1,\"growth\":0.93"};
	const double boxes[][2] = {{480, 270}, {2000, 9}, {7, 900}, {1, 1}};
	for (int i = 0; i < 8 * 3; i++) {
		const int how = i % 3;
		sprintf(own, "%s", gardens[how]);
		add_list("plants", MOST_PLANTS, how ? ",\"speciesId\":\"s1\",\"x\":0,\"tipX\":0,\"y\":1,\"tipY\":1,\"sizeScale\":4" : ",\"sizeScale\":0.2");
		add_list("shadows", how ? 1 : MOST_SHADOWS, how == 1 ? ",\"strength\":1,\"fullness\":1,\"sizeScale\":0.3" : ",\"sizeScale\":4");
		strcat(own, ",\"species\":[");
		for (int k = 0; k < 2; k++) {
			sprintf(own + strlen(own), "%s{\"id\":\"s%d\"%s", k ? "," : "", k, stems[how]);
			add_list("leaves", MOST_ON_STEM, leaves[how]);
			add_list("berries", MOST_ON_STEM, berries[how]);
			add_list("tendrils", MOST_ON_STEM, tendrils[how]);
			strcat(own, ",\"flowers\":[");
			for (int f = 0; f < MOST_ON_STEM; f++) {
				sprintf(own + strlen(own), "%s{\"id\":\"f%d\"%s", f ? "," : "", f, flowers[how]);
				add_list("petals", MOST_PETALS, petals[how]);
				strcat(own, "}");
			}
			strcat(own, "]}");
		}
		strcat(own, "]");
		char settings[300];
		snprintf(settings, sizeof settings, "\"variant\":\"%s\",\"size\":%d,\"stray\":%d,\"cellGap\":%s,\"angle\":%d,\"seed\":4294967295,\"flowShift\":0.4,"
			"\"hasLines\":%s,\"lineWidth\":%d,", styles[i / 3], how == 0 ? 4 : how == 1 ? 90 : 400, how > 0, how ? "0.4" : "0", how * 90 - 90,
			how == 2 ? "true" : "false", how == 2 ? 20 : 1);
		CHECK(read(settings) == LINK_READ);
		for (int k = 0; k < 4; k++) CHECK(is_sound(boxes[k][0], boxes[k][1]));
	}

	/* As large as a wall of screens, and a tall one. */
	own[0] = 0;
	for (int i = 0; i < 8; i++) {
		char settings[100];
		snprintf(settings, sizeof settings, "\"variant\":\"%s\",\"size\":%d,", styles[i], i % 2 ? 20 : 900);
		CHECK(read(settings) == LINK_READ && is_sound(7680, 4320) && is_sound(1080, 7680));
	}

	/* In the sets a user chose, of Skifte's or their own, it's never in its own colours, and plants have all the six they need. */
	Settings settings = settings_default();
	settings.kinds = (uint64_t)1 << K_BOTANICAL;
	settings.own = 1;
	for (int set = 0; set <= SET_OWN; set += set < 5 ? 1 : SET_OWN - set > 0 ? SET_OWN - set : 1) {
		uint64_t used;
		p = settings_try(&settings, K_BOTANICAL, set, 77 + (uint64_t)set, &used);
		CHECK(p.kind == K_BOTANICAL && p.set == set && p.color_count != 1 && !p.share_count && is_sound(640, 360));
		if (set == SET_OWN) CHECK(p.color_count == 6);
	}
	CHECK_DONE();
}
