#include <string.h>

#include "num.h"
#include "spectrogram_parts.h"

/* The sounds each style is made of, and where its seed puts them. Linjal's patternSpectrogramLook.ts: every number here is thrown
 * in the order that it throws them in. */

typedef struct {
	Rng rng;
	SpectrogramVoice *voices;
	int count;
} Deal;

static double thousandths(double x) { return js_round(x * 1000) / 1000; }
static double between(Deal *d, double from, double to) { return thousandths(from + rng_next(&d->rng) * (to - from)); }
static int whole(Deal *d, int from, int to) { return (int)(from + rng_next(&d->rng) * (to - from + 1)); }
static bool chance(Deal *d, double share) { return rng_next(&d->rng) < share; }
#define PICK(d, ...) ((const uint8_t[]){__VA_ARGS__})[whole(d, 0, (int)sizeof((const uint8_t[]){__VA_ARGS__}) - 1)]

/* One more, from where it starts and how long it lasts. No style has as many as there's room for. */
static SpectrogramVoice *add(Deal *d, int sound, double from, double length) {
	SpectrogramVoice *v = &d->voices[d->count < MOST_VOICES - 1 ? d->count++ : d->count];
	*v = USUAL_VOICE;
	v->sound = sound;
	v->x = thousandths(from + length / 2);
	v->length = thousandths(length);
	return v;
}

/* A sentence: words of a few vowels each, the hiss of an s or a t before some, and silence. */
static void speak(Deal *d) {
	double lowest = between(d, 0.03, 0.05), at = between(d, 0.03, 0.09), end = between(d, 0.9, 0.97);
	for (bool is_first = true; at < end - 0.09; is_first = false) {
		if (chance(d, is_first ? 0.75 : 0.6)) {
			double length = between(d, 0.03, 0.06);
			SpectrogramVoice *v = add(d, SOUND_HISS, at, length);
			v->y = between(d, 0.1, 0.38);
			v->reach = between(d, 0.4, 0.75);
			v->breath = between(d, 0.15, 0.4);
			v->strength = between(d, 0.8, 1);
			at += length + between(d, 0.004, 0.018);
		}
		/* One word of the sentence is held, the rest go by. */
		int vowels = is_first ? 1 : whole(d, 1, 2);
		for (int i = 0; i < vowels && at < end - 0.05; i++) {
			double length = fmin(is_first ? between(d, 0.22, 0.34) : between(d, 0.09, 0.22), end - at);
			SpectrogramVoice *v = add(d, SOUND_VOICE, at, length);
			v->y = thousandths(1 - lowest * between(d, 0.85, 1.25));
			v->curve = is_first ? PICK(d, CURVE_ARCH, CURVE_ARCH, CURVE_SONG) : PICK(d, CURVE_ARCH, CURVE_SLIDE, CURVE_SONG, CURVE_HOOK);
			v->bend = between(d, 0.35, 0.8);
			if (chance(d, 0.4)) v->bend *= -0.7;
			v->echoes = whole(d, 26, 34);
			v->echo_fade = 0.12;
			v->resonance = 0.9;
			v->breath = between(d, 0.25, 0.45);
			if (chance(d, 0.25)) v->wobble = between(d, 0.1, 0.3);
			v->strength = between(d, 0.9, 1.05);
			at += length + between(d, 0.004, 0.02);
		}
		at += between(d, 0.04, 0.12);
	}
}

/* A bird on a branch: a few phrases, each a figure of its own, and another bird far off. */
static void sing(Deal *d) {
	enum { TRILL, HOOK, SONG, CHIRPS, WARBLE, WHISTLE, FIGURES };
	double fade = between(d, 0.55, 0.85), home = between(d, 0.6, 0.76), at = between(d, 0.04, 0.1);
	for (int last = FIGURES; at < 0.9;) {
		/* Never the same twice running. */
		int figure = whole(d, 0, last == FIGURES ? FIGURES - 1 : FIGURES - 2);
		figure += figure >= last;
		last = figure;
		SpectrogramVoice v = USUAL_VOICE;
		v.y = thousandths(clamp(home + between(d, -0.12, 0.1), 0.2, 0.86));
		double length;
		if (figure == TRILL || figure == CHIRPS) {
			bool is_trill = figure == TRILL;
			v.repeats = is_trill ? whole(d, 5, 11) : whole(d, 3, 5);
			length = v.repeats * (is_trill ? between(d, 0.026, 0.042) : between(d, 0.03, 0.05));
			v.repeat_gap = is_trill ? 0.4 : 0.35;
			v.curve = is_trill ? CURVE_ARCH : CURVE_SLIDE;
			v.bend = is_trill ? between(d, 0.6, 1.1) : -between(d, 0.7, 1.4);
			v.thickness = is_trill ? 2.6 : 3;
		} else if (figure == WARBLE) {
			length = between(d, 0.1, 0.18);
			v.curve = CURVE_LEVEL;
			v.bend = 0.3;
			v.wobble = between(d, 0.6, 1);
			v.wobble_pace = between(d, 4, 8);
			v.thickness = 2.4;
		} else {
			length = figure == HOOK ? between(d, 0.1, 0.19) : figure == SONG ? between(d, 0.16, 0.28) : between(d, 0.1, 0.17);
			v.curve = figure == HOOK ? CURVE_HOOK : figure == SONG ? CURVE_SONG : PICK(d, CURVE_ARCH, CURVE_SLIDE);
			v.bend = figure == HOOK ? between(d, 0.7, 1.3) : figure == SONG ? between(d, 0.5, 0.95) : between(d, -0.4, 0.4);
			v.thickness = figure == SONG ? 3 : 3.2;
		}
		length = fmin(length, 0.97 - at);
		v.echoes = 2;
		v.echo_fade = fade;
		SpectrogramVoice *put = add(d, SOUND_CALL, at, length);
		v.x = put->x, v.length = put->length;
		*put = v;
		at += length + between(d, 0.03, 0.09);
	}
	if (!chance(d, 0.7)) return;
	int repeats = whole(d, 3, 6);
	double from = between(d, 0.1, 0.5);
	SpectrogramVoice *v = add(d, SOUND_CALL, from, between(d, 0.3, 0.45));
	v->y = between(d, 0.14, 0.26);
	v->repeats = repeats;
	v->repeat_gap = 0.7;
	v->curve = PICK(d, CURVE_SLIDE, CURVE_ARCH);
	v->bend = between(d, -0.3, 0.3);
	v->strength = 0.42;
	v->thickness = 1.4;
}

/* Something large in deep water: long slow glides that lie over each other. */
static void dive(Deal *d) {
	double at = between(d, -0.02, 0.06);
	for (bool is_low = chance(d, 0.5); at < 0.8; is_low = !is_low) {
		double length = between(d, 0.26, 0.48), height = is_low ? between(d, 0.06, 0.13) : between(d, 0.2, 0.32);
		SpectrogramVoice *v = add(d, SOUND_GLIDE, at, length);
		v->y = thousandths(1 - height);
		v->curve = PICK(d, CURVE_SONG, CURVE_ARCH, CURVE_SONG, CURVE_HOOK);
		v->bend = between(d, 0.5, 1);
		if (chance(d, 0.4)) v->bend = -v->bend;
		v->echoes = is_low ? whole(d, 6, 9) : whole(d, 2, 4);
		v->echo_fade = between(d, 0.04, 0.16);
		v->resonance = 0.55;
		v->breath = 0.4;
		v->thickness = is_low ? between(d, 2, 3) : between(d, 2.8, 3.8);
		v->strength = between(d, 0.95, 1.1);
		at += length * between(d, 0.72, 1.05);
	}
	if (!chance(d, 0.5)) return;
	/* Clicks, as they look for the bottom. */
	int repeats = whole(d, 9, 18);
	double from = between(d, 0.1, 0.6);
	SpectrogramVoice *v = add(d, SOUND_BEAT, from, between(d, 0.14, 0.3));
	v->y = between(d, 0.3, 0.45);
	v->repeats = repeats;
	v->repeat_gap = 0.7;
	v->reach = between(d, 0.5, 0.8);
	v->breath = 1;
	v->strength = 0.62;
}

/* A bar of drums: low ones, two loud ones across all pitches, and something thin that keeps time. */
static void drum(Deal *d) {
	/* Where in a bar of sixteen the low drum falls: a bit for each. */
	static const uint16_t KICKS[] = {0x0101, 0x0509, 0x0441, 0x1111, 0x4181, 0x0849};
	const double step = 1 / 16.0, start = 0.008;
	SpectrogramVoice *v;
	for (int kick = KICKS[whole(d, 0, 5)], at = 0; kick >> at; at++) {
		if (!(kick >> at & 1)) continue;
		v = add(d, SOUND_BEAT, start + at * step, step * between(d, 1.4, 2));
		v->y = 0.955;
		v->reach = between(d, 0.16, 0.24);
		v->breath = 0.25;
		v->bend = between(d, 1.3, 2);
		v->echoes = 2;
		v->thickness = 2;
		v->strength = at ? between(d, 0.85, 1) : 1.1;
	}
	int loud = chance(d, 0.7) ? 4 : 8;
	for (int at = loud; at <= 12; at += 8) {
		v = add(d, SOUND_BEAT, start + at * step, step * between(d, 2, 2.8));
		v->y = between(d, 0.5, 0.7);
		v->reach = between(d, 0.75, 1);
		v->breath = 0.85;
		v->thickness = 1.4;
		v->strength = between(d, 0.95, 1.1);
	}
	int often = PICK(d, 8, 16, 16);
	v = add(d, SOUND_BEAT, start, 1);
	v->y = between(d, 0.03, 0.1);
	v->repeats = often;
	v->repeat_gap = often == 8 ? 0.72 : 0.5;
	v->reach = between(d, 0.26, 0.42);
	v->breath = 1;
	v->strength = between(d, 0.55, 0.7);
	if (chance(d, 0.75)) {
		/* One of them is let ring. */
		int at = PICK(d, 6, 10, 14);
		v = add(d, SOUND_BEAT, start + at * step, step * between(d, 2.6, 4));
		v->y = 0.1;
		v->reach = between(d, 0.5, 0.75);
		v->breath = 1;
		v->strength = between(d, 0.62, 0.8);
	}
	if (!chance(d, 0.6)) return;
	/* Three that go down, one after the other. */
	int from = PICK(d, 9, 13);
	for (int i = 0; i < 3; i++) {
		v = add(d, SOUND_BEAT, start + (from + i) * step, step * 1.5);
		v->y = thousandths(0.8 + i * 0.05);
		v->reach = v->breath = 0.1;
		v->bend = 0.6;
		v->echoes = whole(d, 2, 3);
		v->echo_fade = 0.3;
		v->thickness = 1.8;
		v->strength = 0.9;
	}
}

/* A few players: chords held one after another, and one line of its own that climbs over them. */
static void bow(Deal *d) {
	/* Notes as shares of the height in tens of thousandths, low ones first. */
	static const uint16_t CHORDS[][3] = {{360, 450, 540}, {320, 405, 480}, {360, 432, 540}, {270, 405, 506}, {300, 379, 455}};
	int count = whole(d, 2, 4);
	double pitched = between(d, 0.9, 1.15), length = 1.0 / count;
	for (int i = 0; i < count; i++) {
		const uint16_t *chord = CHORDS[whole(d, 0, 4)];
		for (int j = 0; j < 3; j++) {
			SpectrogramVoice *v = add(d, SOUND_STRING, i * length + j * 0.006, length * between(d, 0.9, 0.99));
			v->y = thousandths(1 - chord[j] / 10000.0 * pitched);
			v->curve = CURVE_LEVEL;
			v->bend = 0.3;
			v->echoes = 26;
			v->echo_fade = between(d, 0.14, 0.22);
			v->wobble = between(d, 0.06, 0.16);
			v->wobble_pace = between(d, 1.6, 2.6);
			v->resonance = 0.8;
			v->breath = 0.12;
			v->thickness = 0.8;
			v->strength = between(d, 0.68, 0.8);
		}
	}
	if (!chance(d, 0.8)) return;
	double from = between(d, 0.08, 0.3);
	SpectrogramVoice *v = add(d, SOUND_GLIDE, from, between(d, 0.45, 0.62));
	v->y = thousandths(1 - between(d, 0.1, 0.18));
	v->curve = PICK(d, CURVE_SLIDE, CURVE_ARCH, CURVE_SONG);
	v->bend = between(d, 1.1, 1.9);
	v->echoes = 2;
	v->wobble = between(d, 0.1, 0.25);
	v->wobble_pace = 1.6;
	v->thickness = 2.4;
	v->strength = 1.15;
}

/* One of the places on the dial that no station has yet: `taken` holds a bit for each that one has. */
static double take_place(Deal *d, int *taken) {
	int left = 9 - __builtin_popcount((unsigned)*taken), nth = whole(d, 0, left - 1), place = 0;
	for (;; place++) {
		if (*taken >> place & 1) continue;
		if (!nth--) break;
	}
	*taken |= 1 << place;
	return thousandths(0.07 + place * 0.86 / 8 + between(d, -0.02, 0.02));
}

/* A stretch of the dial: stations that never stop, some that tap, blocks of data, a sweep across. */
static void tune(Deal *d) {
	int taken = 0;
	SpectrogramVoice *v = add(d, SOUND_SIGNAL, 0, 1);
	v->y = take_place(d, &taken);
	v->curve = CURVE_LEVEL;
	v->bend = 0.3;
	v->echoes = PICK(d, 7, 9, 11);
	v->echo_fade = between(d, 0.2, 0.4);
	v->thickness = 1.1;
	v = add(d, SOUND_SIGNAL, 0, 1);
	v->y = take_place(d, &taken);
	v->curve = CURVE_WAVE;
	v->bend = between(d, 0.01, 0.05);
	v->wobble = chance(d, 0.4) ? 0.04 : 0;
	v->wobble_pace = 3;
	v->thickness = between(d, 0.8, 1.4);
	v->strength = between(d, 0.7, 1);
	for (int i = whole(d, 1, 2); i > 0; i--) {
		v = add(d, SOUND_SIGNAL, 0, 1);
		v->y = take_place(d, &taken);
		v->repeats = whole(d, 24, 56);
		v->repeat_gap = 0.2;
		v->curve = CURVE_LEVEL;
		v->bend = 0.3;
		v->echoes = PICK(d, 1, 1, 3);
		v->thickness = between(d, 1, 1.6);
	}
	for (int i = whole(d, 2, 4); i > 0; i--) {
		bool is_burst = chance(d, 0.4);
		double length = is_burst ? between(d, 0.16, 0.5) : between(d, 0.12, 0.3);
		v = add(d, SOUND_DATA, between(d, 0.02, 0.96 - length), length);
		v->y = take_place(d, &taken);
		v->reach = between(d, 0.05, 0.13);
		v->breath = between(d, 0.35, 0.7);
		if (!is_burst) continue;
		v->repeats = whole(d, 3, 9);
		v->repeat_gap = between(d, 0.2, 0.5);
	}
	bool goes_down = chance(d, 0.5);
	double from = between(d, 0.05, 0.3);
	v = add(d, SOUND_SIGNAL, from, between(d, 0.45, 0.65));
	v->y = goes_down ? between(d, 0.08, 0.2) : between(d, 0.9, 0.96);
	v->curve = CURVE_SLIDE;
	v->bend = between(d, 2.4, 3) * (goes_down ? -1 : 1);
	v->thickness = 1.3;
	v->strength = between(d, 0.75, 0.95);
}

int spectrogram_deal(const Pattern *p, SpectrogramVoice voices[MOST_VOICES]) {
	static void (*const STYLES[])(Deal *) = {speak, sing, dive, drum, bow, tune};
	const int lanes = (int)p->spectrogram.lane_count;
	SpectrogramVoice dealt[MOST_VOICES];
	int count = 0;
	for (int lane = 0; lane < lanes; lane++) {
		Deal d = {rng_make(p->seed * 7919.0 + lane * 104729.0 + 31), dealt, 0};
		STYLES[p->variant](&d);
		for (int i = 0; i < d.count && i < MOST_VOICES / lanes; i++) {
			SpectrogramVoice *v = &voices[count++];
			*v = dealt[i];
			v->y = thousandths((lane + v->y) / lanes);
			v->x = clamp(v->x, 0, 1);
			/* They're called v1, v2 and on. */
			v->id[0] = 'v';
			if (count > 9) v->id[1] = (char)('0' + count / 10);
			v->id[1 + (count > 9)] = (char)('0' + count % 10);
		}
	}
	return count;
}
