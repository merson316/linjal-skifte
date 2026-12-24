/* Sashiko, where what Linjal's own output is compared with doesn't reach: the ends of its settings, links that
 * can't be, and what's too much to sew. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "core/link.h"
#include "core/own.h"
#include "core/raster.h"
#include "core/scene.h"

static char json[24000], link[LINK_ROOM];

/* A Sashiko with these settings of its own, and these others before them. */
static enum LinkRead read_with(const char *before, const char *own, Pattern *p) {
	static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
	int length = snprintf(json, sizeof json, "{\"v\":5,\"pattern\":{\"kind\":\"sashiko\",%s\"sashiko\":{%s}}}", before, own);
	size_t at = (size_t)sprintf(link, "https://linjal.app/patterns#");
	for (int i = 0; i < length; i += 3) {
		uint32_t bits = (uint32_t)(uint8_t)json[i] << 16;
		if (i + 1 < length) bits |= (uint32_t)(uint8_t)json[i + 1] << 8;
		if (i + 2 < length) bits |= (uint8_t)json[i + 2];
		for (int k = 0; k < (length - i > 2 ? 4 : length - i + 1); k++) link[at++] = LETTERS[bits >> (18 - 6 * k) & 63];
	}
	link[at] = 0;
	return link_read_how(link, p);
}

static enum LinkRead of(const char *own, Pattern *p) { return read_with("", own, p); }

/* `count` in a list, with ids of their own, and the same in each. */
static const char *list_of(const char *name, int count, const char *each) {
	static char text[20000];
	size_t at = (size_t)sprintf(text, "\"%s\":[", name);
	for (int i = 0; i < count; i++) at += (size_t)sprintf(text + at, "%s{\"id\":\"a%d\"%s}", i ? "," : "", i + 1, each);
	strcpy(text + at, "]");
	return text;
}

/* Every place in a scene is a number, and there are no more of them than there may be. */
static int places_in(const Pattern *p, double w, double h) {
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, p, w, h);
	int places = 0;
	bool sound = true;
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		sound &= item->type != I_LINE || (isfinite(item->width) && item->width > 0);
		for (int k = 0; k < item->chain_count; k++, places += item->chains[k - 1].n)
			for (int at = 0; at < item->chains[k].n; at++) sound &= isfinite(item->chains[k].p[at].x) && isfinite(item->chains[k].p[at].y);
	}
	arena_free(arena);
	return sound ? places : -1;
}

int main(void) {
	Pattern p;
	/* Lists as long as they can be, and one more. */
	const struct {
		const char *name;
		int most;
	} lists[] = {{"motifs", MOST_MOTIFS}, {"seams", MOST_LOTS}, {"hems", MOST_LOTS}, {"mends", MOST_LOTS}, {"stripes", MOST_LOTS}};
	for (int i = 0; i < 5; i++) {
		CHECK(of(list_of(lists[i].name, lists[i].most, ""), &p) == LINK_READ);
		CHECK(of(list_of(lists[i].name, lists[i].most + 1, ""), &p) == LINK_NOT);
	}
	CHECK(of("\"motifs\":[],\"seams\":[],\"hems\":[],\"mends\":[],\"stripes\":[]", &p) == LINK_READ);
	CHECK(!p.sashiko.motif_list_count && !p.sashiko.seam_count && !p.sashiko.hem_count && !p.sashiko.mends_count && !p.sashiko.stripes_count);
	/* As it is when nothing is said: one of each list, and one of a list that has only a name isn't the same. */
	CHECK(of("", &p) == LINK_READ && p.sashiko.seam_count == 1 && p.sashiko.hems[0].row_count == 0 && p.sashiko.mends[0].count == 0);
	CHECK(of("\"hems\":[{\"id\":\"h\"}],\"mends\":[{\"id\":\"m\"}]", &p) == LINK_READ);
	CHECK(p.sashiko.hems[0].row_count == 1 && p.sashiko.mends[0].count == 3);

	/* What can't be. */
	const char *const bad[] = {"\"patchCount\":0", "\"patchCount\":61", "\"patchCount\":3.5", "\"patchCount\":\"3\"", "\"strandCount\":4",
		"\"stitchLength\":0", "\"stitchLength\":0.41", "\"stitchGap\":0.1", "\"motifCount\":0", "\"motifCount\":15", "\"unpickedShare\":0",
		"\"motifs\":{}", "\"motifs\":[{}]", "\"motifs\":[{\"id\":\"\"}]", "\"motifs\":[{\"id\":\"a b\"}]", "\"motifs\":[{\"id\":\"a\"},{\"id\":\"a\"}]",
		"\"motifs\":[{\"id\":\"a\",\"scale\":0.2}]", "\"motifs\":[{\"id\":\"a\",\"turn\":181}]", "\"motifs\":[{\"id\":\"a\",\"motif\":3}]",
		"\"hems\":[{\"id\":\"a\",\"rowCount\":9}]", "\"hems\":[{\"id\":\"a\",\"threadOffset\":0.5}]", "\"seams\":[{\"id\":\"a\",\"inset\":2}]",
		"\"mends\":[{\"id\":\"a\",\"count\":61}]", "\"mends\":[{\"id\":\"a\",\"size\":0}]", "\"stripes\":[{\"id\":\"a\",\"thickness\":0}]",
		"\"stripes\":[{\"id\":\"a\"}", "\"threadColoring\":1"};
	for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) CHECK(of(bad[i], &p) == LINK_NOT);
	CHECK(of("\"threadColoring\":\"rainbow\"", &p) == LINK_NEWER && of("\"motifs\":[{\"id\":\"a\",\"motif\":\"later\"}]", &p) == LINK_NEWER);
	CHECK(of("\"seams\":[{\"id\":\"a\",\"style\":\"knot\"}]", &p) == LINK_NEWER);
	CHECK(of("\"stripes\":[{\"id\":\"a\",\"direction\":\"round\"}]", &p) == LINK_NEWER);

	/* The longest there can be still fits in a link of Skifte's own. */
	Pattern again;
	for (int i = 0; i < SASHIKO_STYLES; i++) {
		CHECK(of("", &p) == LINK_READ);
		Sashiko *s = &p.sashiko;
		s->motif_list_count = MOST_MOTIFS;
		s->seam_count = s->hem_count = s->mends_count = s->stripes_count = MOST_LOTS;
		for (int k = 0; k < MOST_MOTIFS; k++) {
			s->motifs[k] = (SewnMotif){.motif = i, .share = 1 / 3.0, .scale = 4 / 3.0, .turn = -179.123456789};
			sprintf(s->motifs[k].id, "a-very-long-name-here-%02d", k);
		}
		for (int k = 1; k < MOST_LOTS; k++) {
			s->seams[k] = s->seams[0], s->hems[k] = s->hems[0], s->mends[k] = s->mends[0], s->stripes[k] = s->stripes[0];
			sprintf(s->seams[k].id, "a-very-long-name-here-%02d", k);
			strcpy(s->hems[k].id, s->seams[k].id);
			strcpy(s->mends[k].id, s->seams[k].id);
			strcpy(s->stripes[k].id, s->seams[k].id);
		}
		CHECK(link_make(&p, 100, 1920, 1080, link) && link_read(link, &again));
		CHECK(again.sashiko.motifs[23].motif == i && strcmp(again.sashiko.stripes[5].id, "a-very-long-name-here-05") == 0);
	}

	/* The colours of the sets chosen, where a seed would have it in its own. */
	for (uint32_t seed = 0; seed < 4000; seed++) {
		p = pattern_of(seed);
		if (p.kind != K_SASHIKO || p.set != SET_ITS_OWN) continue;
		again = pattern_in_set(seed);
		CHECK(again.set != SET_ITS_OWN && again.line_width == p.line_width && again.sashiko.patch_count == p.sashiko.patch_count);
	}

	/* As much as a link can ask for, in boxes of any shape: held to what can be sewn. */
	const char *const most[] = {
		"\"patchCount\":60,\"strandCount\":3,\"stitchLength\":0.04,\"stitchGap\":0.15,\"chalkStrength\":1,\"crookedness\":1,"
		"\"seams\":[{\"id\":\"a\",\"style\":\"cross\",\"stitchScale\":0.4},{\"id\":\"b\"}],\"hems\":[{\"id\":\"a\",\"rowCount\":8,\"stitchScale\":0.4}],"
		"\"mends\":[{\"id\":\"a\",\"count\":60,\"size\":0.6},{\"id\":\"b\",\"count\":60,\"size\":0.6},{\"id\":\"c\",\"count\":60,\"size\":0.04}]",
		"\"stitchLength\":0.4,\"stitchGap\":2,\"meetingGap\":3,\"slack\":1,\"wobble\":1,\"motifs\":[{\"id\":\"a\",\"motif\":\"steps\",\"scale\":0.25}]",
		"\"hems\":[{\"id\":\"a\",\"rowCount\":8,\"inset\":3,\"spacing\":6}],\"patchCount\":2,\"relief\":1"};
	const char *const others[] = {"\"size\":1,\"lineWidth\":0.1,", "\"size\":1000000,\"lineWidth\":40,", "\"size\":90,\"flowShift\":-0.3,\"lineDashOffset\":7.3,\"colorOffset\":0.6,"};
	const double boxes[][2] = {{1920, 1080}, {2, 2}, {60, 4000}, {9000, 700}};
	for (int i = 0; i < 9; i++) {
		CHECK(read_with(others[i % 3], most[i / 3], &p) == LINK_READ);
		int places = places_in(&p, boxes[i % 4][0], boxes[i % 4][1]);
		CHECK(places >= 0 && places < 4000000);
	}
	static uint8_t pixels[64 * 36 * 4];
	CHECK(of(most[2], &p) == LINK_READ && draw_pattern(&p, 64, 36, pixels));
	CHECK_DONE();
}
