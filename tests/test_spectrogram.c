/* What links can ask of Spectrogram that the fixtures don't reach: every setting at its ends, as many voices of as many lines as
 * there can be, pictures from a pixel to 8K and very tall ones, and what isn't one. None may take long or draw past what it may. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "check.h"
#include "core/link.h"
#include "core/raster.h"

static const char LETTERS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

static char json[32000], own[30000], link[LINK_ROOM];

/* A link with these settings, and these of Spectrogram's own. */
static enum LinkRead read(const char *settings, const char *of_it, Pattern *p) {
	size_t length = (size_t)snprintf(json, sizeof json, "{\"v\":17,\"pattern\":{\"kind\":\"spectrogram\",%s\"spectrogram\":{%s}}}", settings, of_it);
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

/* Voices of one sound, spread over the picture, with these settings each. */
static void add_voices(int count, const char *sound, const char *each) {
	char *at = own + strlen(own);
	at += sprintf(at, "%s\"dealsVoices\":false,\"voices\":[", own[0] ? "," : "");
	for (int i = 0; i < count; i++)
		at += sprintf(at, "%s{\"id\":\"v%d\",\"sound\":\"%s\",\"x\":%.3f,\"y\":%.3f%s}", i ? "," : "", i + 1, sound, i * 7 % 40 / 40.0, i * 11 % 40 / 40.0, each);
	sprintf(at, "]");
}

/* Whether all that's drawn is somewhere, has a width, and is no more than there may be: runs, or marks, over all the steps. */
static bool is_sound(const Pattern *p, double w, double h) {
	Arena *arena = arena_new();
	Scene scene = scene_make(arena, p, w, h);
	bool sound = scene.count > 0;
	double count = 0;
	for (int i = 0; i < scene.count; i++) {
		const Item *item = &scene.items[i];
		for (int k = 0; k < item->shape.n; k++)
			for (int at = 0; at < item->shape.v[k].n; at++) sound &= isfinite(item->shape.v[k].p[at].x) && isfinite(item->shape.v[k].p[at].y);
		if (item->type != I_SPECKS && item->type != I_DOTS) continue;
		count += item->spot_count;
		sound &= isfinite(item->width) && item->width > 0;
		for (int k = 0; k < item->spot_count; k++) {
			if (item->type == I_DOTS) sound &= isfinite(item->spots[k].x) && isfinite(item->spots[k].y);
			else sound &= isfinite(item->specks[k].from.x + item->specks[k].from.y + item->specks[k].to.x + item->specks[k].to.y);
		}
	}
	arena_free(arena);
	if (count > 500000) printf("%g marks at %gx%g\n", count, w, h);
	return sound && count <= 500000; /* two copies while it goes by, and what a coarser grid still has over */
}

int main(void) {
	Pattern p;
	const double boxes[][2] = {{480, 270}, {7680, 4320}, {2000, 9}, {7, 7680}, {1080, 7680}, {1, 1}};
	const int box_count = sizeof boxes / sizeof *boxes;
	const char *const drawn[] = {"cells", "lines", "dots"}, *const layouts[] = {"straight", "round"};
	const char *const sounds[] = {"call", "voice", "glide", "string", "beat", "hiss", "signal", "data"};
	const char *const ends[] = {
		"\"roundSize\":0.3,\"holeSize\":0,\"laneCount\":1,\"pitchStretch\":0,\"cellStretch\":0.5,\"colorSteps\":2,\"contrast\":0,\"brightness\":-1,"
		"\"glowStrength\":0,\"frayStrength\":0,\"tailLength\":0,\"noiseStrength\":0",
		"\"roundSize\":2.5,\"holeSize\":0.9,\"laneCount\":8,\"pitchStretch\":1,\"cellStretch\":12,\"colorSteps\":24,\"contrast\":1,\"brightness\":1,"
		"\"glowStrength\":3,\"frayStrength\":2,\"tailLength\":0.5,\"noiseStrength\":1",
		/* Noise all over in the finest cells: the most there is to draw. */
		"\"roundSize\":2.5,\"holeSize\":0,\"laneCount\":1,\"cellStretch\":0.5,\"colorSteps\":24,\"contrast\":0,\"brightness\":1,\"glowStrength\":3,"
		"\"frayStrength\":2,\"tailLength\":0.5,\"noiseStrength\":1",
	};
	const char *const voices[] = {
		",\"length\":0.005,\"bend\":-3,\"echoes\":1,\"repeats\":1,\"thickness\":0.3,\"strength\":0,\"reach\":0.01,\"wobblePace\":0.2",
		",\"length\":1,\"bend\":3,\"echoes\":60,\"repeats\":64,\"repeatGap\":0.95,\"thickness\":8,\"strength\":2,\"reach\":2,\"wobble\":1,\"wobblePace\":12,"
		"\"breath\":0.5,\"resonance\":1,\"echoFade\":0",
	};
	/* Every way it's drawn at the ends of all its settings, in one box after another. */
	static uint8_t pixels[701 * 397 * 4];
	int turn = 0;
	for (int e = 0; e < 3; e++)
		for (int d = 0; d < 3; d++)
			for (int l = 0; l < 2; l++) {
				char settings[200];
				snprintf(settings, sizeof settings, "\"size\":%d,\"seed\":4294967295,\"flowShift\":%s,", e == 1 && d ? 170 : 1, turn % 2 ? "0.4" : "0");
				snprintf(own, sizeof own, "%s,\"drawnAs\":\"%s\",\"layout\":\"%s\",\"sweeps\":[{\"id\":\"a\",\"at\":0.5,\"fade\":0},{\"id\":\"b\",\"at\":-0.01,\"fade\":1}]",
					ends[e], drawn[d], layouts[l]);
				CHECK(read(settings, own, &p) == LINK_READ);
				for (int k = 0; k < 2; k++) CHECK(is_sound(&p, boxes[(turn + k * 3) % box_count][0], boxes[(turn + k * 3) % box_count][1]));
				CHECK(draw_pattern(&p, turn % 3 ? 160 : 23, turn % 3 ? 90 : 700, pixels));
				turn++;
			}
	/* Every sound, few and many, short and long. */
	for (int s = 0; s < 8; s++)
		for (int e = 0; e < 2; e++) {
			sprintf(own, "%s", ends[(s + e) % 3]);
			add_voices(e ? MOST_VOICES : 3, sounds[s], voices[e]);
			CHECK(read("\"size\":1,", own, &p) == LINK_READ);
			clock_t began = clock();
			CHECK(is_sound(&p, boxes[(s + e) % box_count][0], boxes[(s + e) % box_count][1]));
			CHECK((double)(clock() - began) / CLOCKS_PER_SEC < 20); /* with all the checks in, on a busy machine */
		}

	/* A ring so wide that none of it is in the picture: there's nothing of it to see, and nothing to hush past its end. */
	CHECK(read("", "\"layout\":\"round\",\"roundSize\":2.5,\"holeSize\":0.9,\"laneCount\":8,\"cellStretch\":0.5", &p) == LINK_READ);
	is_sound(&p, 1080, 1080);
	CHECK(draw_pattern(&p, 397, 397, pixels));

	/* What isn't one. */
	own[0] = 0;
	add_voices(MOST_VOICES + 1, "call", "");
	CHECK(read("", own, &p) == LINK_NOT);
	const char *const wrong[] = {"\"laneCount\":9", "\"laneCount\":2.5", "\"colorSteps\":1", "\"drawnAs\":3", "\"voices\":{}", "\"voices\":[{}]",
		"\"voices\":[{\"id\":\"a\"},{\"id\":\"a\"}]", "\"voices\":[{\"id\":\"a\",\"echoes\":61}]", "\"voices\":[{\"id\":\"a\",\"length\":0}]",
		"\"sweeps\":[{\"id\":\"a\",\"at\":101}]", "\"cellStretch\":0", "\"holeSize\":1"};
	for (size_t i = 0; i < sizeof wrong / sizeof *wrong; i++) CHECK(read("", wrong[i], &p) == LINK_NOT);

	/* A name it doesn't know may be a later Linjal's. */
	CHECK(read("", "\"drawnAs\":\"rays\"", &p) == LINK_NEWER && read("", "\"voices\":[{\"id\":\"a\",\"curve\":\"loop\"}]", &p) == LINK_NEWER);

	/* Cells side by side leave no seam, whatever part of a pixel they end on: all of it as loud as can be is one color. */
	sprintf(own, "\"brightness\":1,\"contrast\":0,\"frayStrength\":0,\"colorSteps\":2");
	add_voices(1, "data", ",\"x\":0.5,\"length\":1,\"reach\":2,\"strength\":2,\"breath\":1");
	char *y = strstr(own, "\"y\":0.000");
	CHECK(y);
	memcpy(y, "\"y\":0.500", 9);
	CHECK(read("\"size\":7,\"colors\":[\"#000000\",\"#ffffff\"],", own, &p) == LINK_READ && draw_pattern(&p, 701, 397, pixels));
	int seams = 0;
	for (int row = 1; row < 396; row++)
		for (int x = 1; x < 700; x++) {
			const uint8_t *at = &pixels[(row * 701 + x) * 4];
			/* Darker than what's on both sides of it. */
			seams += (at[0] + 2 < at[-4] && at[0] + 2 < at[4]) && (at[0] + 2 < at[-701 * 4] && at[0] + 2 < at[701 * 4]);
		}
	CHECK(seams == 0);
	CHECK_DONE();
}
