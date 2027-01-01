/* What lab.py draws with.
 * engine deal <kind> <set|-1> <from> <count>: as the app picks them
 * engine throw <kind> <set|-1> <from> <count>: before any is passed over
 * engine draw <screen w> <screen h> <w> <h>: links on stdin, and for each a byte (1 if it could be drawn) and its RGB
 * engine whole: links on stdin, and for each one with every setting in it, or nothing if it can't be read
 * engine judge: links on stdin, and for each whether it's odd, whether it's scarce, and its worth */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/link.h"
#include "core/raster.h"
#include "core/worth.h"

static char link[LINK_ROOM + 2];

static bool next_link(Pattern *p, bool *good) {
	if (!fgets(link, sizeof link, stdin)) return false;
	link[strcspn(link, "\n")] = 0;
	*good = link_read(link, p);
	return true;
}

static void deal(int kind, int set, unsigned from, int count, bool picked) {
	Settings s = settings_default();
	for (unsigned n = from; n < from + (unsigned)count; n++) {
		uint64_t used;
		Pattern p = picked ? settings_try_good(&s, kind, set, n * 7919u, 1920, 1080, &used) : settings_try(&s, kind, set, n * 7919u, &used);
		if (!link_make(&p, 100, 1920, 1080, link)) link[0] = 0;
		printf("%u %s\n", n, link);
	}
}

static void draw(int screen_w, int screen_h, int w, int h) {
	const size_t count = (size_t)w * h;
	uint8_t *pixels = malloc(count * 4), *out = malloc(count * 3 + 1);
	Pattern p;
	for (bool good; pixels && out && next_link(&p, &good);) {
		memset(out, 0, count * 3 + 1);
		if (good && draw_preview_of(&p, 100, screen_w, screen_h, w, h, pixels)) {
			out[0] = 1;
			for (size_t i = 0; i < count; i++)
				for (int c = 0; c < 3; c++) out[1 + i * 3 + c] = pixels[i * 4 + 2 - c];
		}
		fwrite(out, 1, count * 3 + 1, stdout);
	}
	free(pixels);
	free(out);
}

int main(int count, char **args) {
	const char *what = count > 1 ? args[1] : "";
	Pattern p;
	if (count == 6 && (!strcmp(what, "deal") || !strcmp(what, "throw")))
		deal(atoi(args[2]), atoi(args[3]), (unsigned)atoi(args[4]), atoi(args[5]), *what == 'd');
	else if (count == 6 && !strcmp(what, "draw")) draw(atoi(args[2]), atoi(args[3]), atoi(args[4]), atoi(args[5]));
	else if (!strcmp(what, "whole"))
		for (bool good; next_link(&p, &good);) puts(good && link_make(&p, 100, 1920, 1080, link) ? link : "");
	else if (!strcmp(what, "judge"))
		for (bool good; next_link(&p, &good);)
			if (good) printf("%d %d %.3f\n", pattern_is_odd(&p), pattern_is_scarce(&p), pattern_worth(&p, 100, 1920, 1080));
			else puts("? ? ?");
	else if (!strcmp(what, "names"))
		for (int i = 0; i < KIND_COUNT; i++) puts(KINDS[i].name);
	else return 1;
	return 0;
}
