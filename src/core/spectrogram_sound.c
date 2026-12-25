#include <stdlib.h>

#include "num.h"
#include "own.h"
#include "spectrogram_parts.h"

/* The sound under a Spectrogram: how loud each pitch is at each moment, on a grid of cells, from its voices. Loudness is added up
 * as a real one's is, as energy, and only then made a share of the loudest on a scale by factors: that's what makes lines glow and
 * lets quiet things show. Linjal's patternSpectrogramSound.ts, whose sums are in floats where these are. */

#define LINE 0.0042   /* how thick a line of a voice is, as a share of the height */
#define THINNEST 0.62 /* in cells, or lines would come and go between two rows */
#define SILENT 1e-7   /* energy below this can't be seen at any setting */
#define SIDEBAND 0.011 /* how far apart the lines on either side of a signal are, in pitch */
#define QUIET 0.3     /* less than this share of the loudest is the ground's */
enum { MOST_ACROSS = 2000, MOST_ECHOES = 60, RESONANCES = 4, WORDS = 5 };

/* What laying a voice needs to know of the grid. A row at a time from the lowest. */
typedef struct {
	Arena *arena;
	int columns, rows;
	float *tone, *breath, *gust; /* what sounds as lines, and what's noise that long or short specks show in */
	double *pitch_of_row;
	double spread, whole_spread; /* how much low notes are spread out: with none, pitch is as high as it's up the picture */
	double glow, fray;
} Room;

static double row_of(const Room *room, double pitch) {
	double height = room->spread < 1e-3 ? pitch : log(1 + room->spread * pitch) / room->whole_spread;
	return height * room->rows - 0.5;
}

/* --- A voice --- */

/* What a voice throws once for itself: its resonances, and how its lines differ. */
typedef struct {
	const SpectrogramVoice *voice;
	Rng rng;
	double phase, song[6];
	int steps;
	struct {
		double strength, at[WORDS + 1];
	} resonances[RESONANCES];
	struct {
		double strength, starts, ends;
	} lines[MOST_ECHOES];
} Character;

static bool is_noise(const SpectrogramVoice *voice) {
	return voice->sound == SOUND_BEAT || voice->sound == SOUND_HISS || voice->sound == SOUND_DATA;
}

/* The stretches of pitch a voice is louder in, in hundredths: from and to where, and how loud at least and at most. */
static const float WHERE[RESONANCES][4] = {{4.5f, 17, 100, 100}, {19, 44, 35, 95}, {50, 68, 12, 60}, {76, 93, 4, 35}};

static void take_character(Character *c, const SpectrogramVoice *voice, double seed) {
	c->voice = voice;
	c->rng = rng_make(seed * 977 + own_place(voice->id) * 131.0 + 7);
	c->steps = voice->sound == SOUND_VOICE ? WORDS : 1;
	c->phase = rng_next(&c->rng) * TAU;
	for (int i = 0; i < 6; i++) c->song[i] = i ? rng_next(&c->rng) * 1.7 - 0.7 : rng_next(&c->rng) * 0.5;
	for (int i = 0; i < RESONANCES; i++) {
		double part[4];
		for (int k = 0; k < 4; k++) part[k] = (double)WHERE[i][k] / 100;
		c->resonances[i].strength = lerp(part[2], part[3], rng_next(&c->rng));
		for (int k = 0; k <= c->steps; k++) c->resonances[i].at[k] = lerp(part[0], part[1], rng_next(&c->rng));
	}
	/* A noise has none, and mustn't be another noise with another number of them. */
	for (int i = 0; i < (is_noise(voice) ? 1 : voice->echoes); i++) {
		c->lines[i].strength = rng_next(&c->rng);
		c->lines[i].starts = rng_next(&c->rng);
		c->lines[i].ends = rng_next(&c->rng);
	}
}

/* Where its resonances are at a share of its time. */
static void resonances_at(const Character *c, double share, double at[RESONANCES]) {
	double along = share * c->steps;
	int from = (int)fmin(floor(along), c->steps - 1);
	for (int i = 0; i < RESONANCES; i++) at[i] = lerp(c->resonances[i].at[from], c->resonances[i].at[from + 1], smooth(along - from));
}

static double loudness_at(const Character *c, const double at[RESONANCES], double pitch, double wide) {
	static const double WIDTHS[] = {0.05, 0.06, 0.07, 0.08};
	double sum = 0;
	for (int i = 0; i < RESONANCES; i++) {
		double off = (pitch - at[i]) / (WIDTHS[i] * wide);
		if (off * off < 14) sum += c->resonances[i].strength * exp(-off * off);
	}
	return sum;
}

/* A smooth line through a voice's song. */
static double song_at(const double song[6], double share) {
	double at = clamp(share, 0, 1) * 5;
	int from = (int)fmin(floor(at), 4);
	double t = at - from, a = song[from > 0 ? from - 1 : 0], b = song[from], c = song[from + 1], d = song[from < 4 ? from + 2 : 5];
	return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

static double arch(double share) { return sin(M_PI * clamp(share * 0.94 + 0.03, 0, 1)); }

/* How far a voice's pitch has gone at a share of its time: 0 is where it stands, 1 its whole bend. */
static double bent_at(const Character *c, double share) {
	switch (c->voice->curve) {
	case CURVE_ARCH: return arch(share);
	case CURVE_SLIDE: return share * sqrt(share);
	case CURVE_HOOK: return share < 0.4 ? 1 - smooth(share / 0.4) : 0.55 * ((share - 0.4) / 0.6) * ((share - 0.4) / 0.6);
	case CURVE_WAVE: return sin(TAU * 1.5 * share);
	case CURVE_SONG: return song_at(c->song, share);
	default: return 0;
	}
}

/* How loud the whole of a voice is as it goes, by what it is. */
static double swell_at(int sound, double share, double phase) {
	switch (sound) {
	case SOUND_VOICE: return 0.3 + 0.7 * sqrt(arch(share));
	case SOUND_STRING: return 0.45 + 0.55 * sqrt(arch(share));
	case SOUND_SIGNAL: return 1;
	case SOUND_GLIDE: return arch(share) * (0.8 + 0.2 * sin(share * 17 + phase));
	default: return smooth(share / 0.12) * (1 - 0.75 * share * share); /* a call sets in at once and dies away */
	}
}

/* Smooth noise along one line, from 0 to 1, a value every so many columns. */
static double *flicker(Room *room, Rng *rng, double length) {
	int count = (int)ceil(length) + 2;
	double *values = arena_alloc(room->arena, (size_t)count * sizeof *values);
	for (int i = 0; i < count; i++) values[i] = rng_next(rng);
	return values;
}

static double flicker_at(const double *values, double at) {
	int from = (int)at;
	return lerp(values[from], values[from + 1], smooth(at - from));
}

/* A stretch of line one column long: brightest in its middle row, with a faint glow above and below. A steep one is spread over
 * all the rows it passes in that column, or it would be dots. */
static void lay_line(Room *room, int column, double row, double energy, double thickness, double skirt, double rise) {
	double own = fmax(LINE * thickness * room->rows, THINNEST), smear = fabs(rise) * 0.62;
	double width = sqrt(own * own + smear * smear), peak = energy * sqrt(own / width);
	if (peak < SILENT) return;
	double reach = ceil(fmax(width * 3.2, own * 10 * fmin(room->glow, 1.6) + smear)), shine = own * (1.6 + room->glow) + smear;
	int from = (int)fmax(js_round(row) - reach, 0), to = (int)fmin(js_round(row) + reach, room->rows - 1);
	for (int r = from; r <= to; r++) {
		double off = r - row, core = (off / width) * (off / width), far = 1 + (off / shine) * (off / shine), halo = peak / (far * far);
		size_t at = (size_t)r * room->columns + column;
		room->tone[at] += (core < 12 ? peak * exp(-core) : 0) + halo * 0.014 * room->glow;
		room->breath[at] += halo * skirt;
	}
}

/* When a sound comes and goes, as shares of the way across; and in columns, whole ones and one at the least, so that short ones are
 * as crisp as long. */
typedef struct {
	int start, length;
	double pitch, middle, loud;
} Stretch;

static int in_round(int column, int columns) { return (column % columns + columns) % columns; }

/* One go of a voice that sings: its lines over each other, and the breath between them. */
static void lay_sung(Room *room, Character *c, const Stretch *stretch) {
	const SpectrogramVoice *voice = c->voice;
	const int columns = room->columns, length = stretch->length, echoes = (int)voice->echoes;
	const bool is_signal = voice->sound == SOUND_SIGNAL, is_stack = echoes > 3 && !is_signal;
	/* How many columns it takes to set in and to stop: none of one that's hardly there. */
	const double edge = is_signal ? 0.8 : fmin(clamp(length * 0.03, 1.2, 5), fmax(length / 2.0, 1));
	const double fade = is_stack ? 0.02 + voice->echo_fade * 0.4 : voice->echo_fade * 3.2;
	const double every = 0.035 * columns; /* a line flickers about as often whatever its length */
	const double wobbles = TAU * voice->wobble_pace * 10 * ((double)length / columns);
	double *flickers[MOST_ECHOES], was[MOST_ECHOES];
	for (int i = 0; i < echoes; i++) flickers[i] = flicker(room, &c->rng, length / every), was[i] = NAN;
	for (int k = 0; k < length; k++) {
		const double share = (k + 0.5) / length;
		const int column = in_round(stretch->start + k, columns);
		const double wobble = voice->wobble == 0 ? 0 : voice->wobble * 0.16 * sin(wobbles * share + c->phase) * smooth(share * 5);
		const double lowest = stretch->pitch * pow(2, voice->bend * bent_at(c, share) + wobble);
		const double swell = swell_at(voice->sound, share, c->phase);
		double louder[RESONANCES];
		if (is_stack) resonances_at(c, share, louder);
		for (int echo = 0; echo < echoes; echo++) {
			/* A signal has its other lines on both sides of it, a voice at twice, three times its pitch. */
			const int step = is_signal ? (echo % 2 ? -1 : 1) * ((echo + 1) / 2) : echo;
			const double at = is_signal ? lowest + step * SIDEBAND : lowest * (echo + 1);
			if (at > 1.03) break;
			/* The higher a line, the later it may set in and the sooner it may stop. */
			const double high = (double)echo / echoes;
			const double sets = is_stack ? c->lines[echo].starts * (0.015 + 0.1 * high) : 0;
			const double stops = is_stack ? 1 - c->lines[echo].ends * (0.02 + 0.22 * high) : 1;
			const double near = fmin((share - sets) * length + 0.5, (stops - share) * length + 0.5);
			if (at <= 0 || near <= 0) {
				was[echo] = NAN;
				continue;
			}
			double energy = stretch->loud * swell * swell * smooth(near / edge) * exp(-abs(step) * fade);
			if (is_stack) {
				energy *= lerp(1, 0.004 + loudness_at(c, louder, at, 1), voice->resonance);
				energy *= lerp(1, 0.25 + 1.4 * c->lines[echo].strength, voice->resonance * 0.6);
			}
			const double flickering = flicker_at(flickers[echo], k / every);
			energy *= lerp(1, 0.12 + 1.6 * flickering * flickering, fmin(room->fray, 1) * (is_stack ? 0.75 : 0.45));
			const double row = row_of(room, at);
			lay_line(room, column, row, energy, voice->thickness * (0.75 + 0.4 * swell), voice->breath * 0.12, isnan(was[echo]) ? 0 : row - was[echo]);
			was[echo] = row;
		}
		if (!(voice->breath > 0) || !is_stack) continue;
		/* Words begin and end sharply, and what glides comes out of nothing and goes back to it. */
		const double sets = voice->sound == SOUND_GLIDE ? swell * swell : smooth(share * 25) * smooth((1 - share) * 14);
		const double around = stretch->loud * voice->breath * 0.035 * sets;
		for (int r = 0; r < room->rows; r++)
			room->breath[(size_t)r * columns + column] += around * (0.03 + loudness_at(c, louder, room->pitch_of_row[r], 1.7));
	}
}

/* One go of a noise: a cloud, a hit that dies away sooner the higher it is, or a block of data. */
static void lay_noise(Room *room, Character *c, const Stretch *stretch) {
	const SpectrogramVoice *voice = c->voice;
	const int columns = room->columns, rows = room->rows, length = stretch->length;
	const bool is_beat = voice->sound == SOUND_BEAT, is_data = voice->sound == SOUND_DATA;
	/* Rows next to each other hold on about as long, so a hit's edge is torn into tongues. */
	const double *tongues = flicker(room, &c->rng, 90), *grain = flicker(room, &c->rng, 400);
	const double *stripes = flicker(room, &c->rng, length - 2); /* as many as there are columns */
	const double loud = stretch->loud, dense = is_beat ? voice->breath : 0.15 + voice->breath * 0.85;
	const int lasting = is_beat ? (int)ceil(length * 1.6) : length;
	for (int r = 0; r < rows; r++) {
		const double height = (r + 0.5) / rows, off = (height - stretch->middle) / voice->reach;
		const double body = is_data ? fabs(off) <= 0.5 : exp(-off * off * 2.2);
		if (body < 1e-4) continue;
		const double torn = lerp(1, 0.55 + 0.9 * flicker_at(tongues, height * 88), fmin(room->fray, 1));
		const double own = lerp(1, 0.4 + 1.2 * flicker_at(grain, height * 390), fmin(room->fray, 1) * 0.8);
		/* It rings the longest where it's lowest: the slope of a drum's right edge. */
		const double holds = length * 0.2 * torn * lerp(1.25, 0.4, sqrt(room->pitch_of_row[r]));
		const double lean = 0.03 * sin(height * 31 + c->phase) + 0.02 * sin(height * 83 + c->phase * 3);
		for (int k = 0; k < lasting; k++) {
			const size_t at = (size_t)r * columns + in_round(stretch->start + k, columns);
			if (is_beat) {
				room->gust[at] += loud * dense * body * own * 0.9 * exp(-k / holds);
			} else if (is_data) {
				/* Two columns to a stripe, some of them left out, and a line along either edge. */
				const double stripe = stripes[k >> 1];
				room->gust[at] += loud * dense * (0.05 + 0.5 * stripe * stripe);
				if (fabs(off) > 0.5 - 1.2 / rows / voice->reach) room->tone[at] += loud * 0.25;
			} else {
				const double share = (k + 0.5) / length, edges = smooth((share + lean) / 0.07) * smooth((1 - share + lean) / 0.16);
				room->gust[at] += loud * dense * body * edges * 0.32;
			}
		}
	}
	if (!is_beat || voice->breath >= 1) return;
	/* The drum's own note, which falls to where it stays as the skin comes to rest. */
	const double note = loud * (1 - voice->breath);
	double was = NAN;
	for (int k = 0; k < length * 2.2; k++) {
		const double t = k / (length * 0.32), now = stretch->pitch * pow(2, voice->bend * exp(-t * 2.4));
		for (int echo = 0; echo < voice->echoes; echo++) {
			const double row = row_of(room, now * (1 + echo * 0.72));
			const double energy = note * exp(-t * (0.8 + echo * 0.7) - echo * voice->echo_fade * 2.4);
			lay_line(room, in_round(stretch->start + k, columns), row, energy, voice->thickness * 2.2, 0.03, echo || isnan(was) ? 0 : row - was);
			if (!echo) was = row;
		}
	}
}

/* All the times a voice comes: evenly, some of a signal's cut short or left out, as if keyed. */
static void lay_voice(Room *room, const SpectrogramVoice *voice, double seed) {
	Character c;
	take_character(&c, voice, seed);
	const int repeats = (int)voice->repeats;
	const double every = voice->length / repeats, span = every * (repeats > 1 ? 1 - voice->repeat_gap : 1), first = voice->x - voice->length / 2;
	Rng keyed = rng_make(seed * 613 + own_place(voice->id) * 197.0 + 3);
	double keys[64];
	int shown = 0;
	for (int i = 0; i < repeats; i++) {
		double key = repeats > 1 && voice->sound == SOUND_SIGNAL ? rng_next(&keyed) : 1;
		keys[i] = key < 0.2 ? 0 : key < 0.6 ? 0.45 : 1;
		shown += first + i * every + span * keys[i] > first + i * every;
	}
	const double middle = 1 - voice->y, pitch = room->pitch_of_row[(int)clamp(floor(middle * room->rows), 0, room->rows - 1)];
	for (int i = 0; i < repeats; i++) {
		const double from = first + i * every, to = from + span * keys[i];
		if (!(to > from)) continue;
		const int start = (int)js_round(from * room->columns);
		Stretch stretch = {start, (int)fmax(js_round(to * room->columns) - start, 1), pitch, middle, voice->strength * voice->strength};
		if (shown > 1) stretch.loud *= 0.6 + 0.4 * rng_next(&c.rng);
		if (is_noise(voice)) {
			lay_noise(room, &c, &stretch);
			continue;
		}
		/* A signal is on its note each time. Anything else comes a little higher or lower. */
		if (shown > 1 && voice->sound != SOUND_SIGNAL) stretch.pitch *= 1 + (rng_next(&c.rng) - 0.5) * 0.05;
		lay_sung(room, &c, &stretch);
	}
}

/* Each line of a voice with its glow, its breath, a noise's cloud: that's what a picture takes to make. */
double sound_load(const SpectrogramVoice *voices, int count, double columns, double rows, double glow) {
	double sum = 0;
	for (int i = 0; i < count; i++) {
		const SpectrogramVoice *v = &voices[i];
		const bool noise = is_noise(v);
		double own = fmax(LINE * (v->thickness * (noise ? 2.2 : 1.15)) * rows, THINNEST), reach = own * fmax(3.2, 10 * fmin(glow, 1.6));
		/* Placing a line takes as long as some twelve cells of it. */
		double lines = v->echoes * (fmin((reach * 2 + 2) / rows, 1) + 12 / rows);
		double length = fmax(v->length, v->repeats / columns); /* a stretch is a column at the least */
		if (noise) lines = (v->sound == SOUND_HISS ? 3 : 1.6) + (v->sound == SOUND_BEAT && v->breath < 1 ? 2.2 * lines : 0);
		else if (v->breath > 0 && v->echoes > 3 && v->sound != SOUND_SIGNAL) lines += 4;
		sum += length * lines;
	}
	return sum;
}

/* --- Noise as a recording has it --- */

/* Soft specks in two parts whose squares are its strength, `across` of them along and `up` of them up. It comes round where time does. */
typedef struct {
	int across, up;
	float *parts[2];
	double *shifts;
} Specks;

static Specks specks_of(Arena *arena, double seed, int rows, int across, int up) {
	Rng rng = rng_make(seed);
	const size_t count = (size_t)across * (up + 2);
	Specks s = {across, up, {arena_alloc(arena, count * sizeof(float)), arena_alloc(arena, count * sizeof(float))},
		arena_alloc(arena, (size_t)(up + 2) * sizeof(double))};
	/* Few rows look at few of the lines of specks; the rest only have their throws taken. */
	bool *is_seen = arena_alloc(arena, (size_t)(up + 2));
	for (int r = 0; r < rows; r++) {
		int line = (int)((r + 0.5) / rows * up);
		is_seen[line] = is_seen[line + 1] = true;
	}
	for (size_t i = 0; i < count; i++) {
		double near = rng_next(&rng), turn = rng_next(&rng) * TAU;
		if (!is_seen[i / across]) continue;
		double size = sqrt(-log(1 - near));
		s.parts[0][i] = (float)(size * cos(turn));
		s.parts[1][i] = (float)(size * sin(turn));
	}
	for (int i = 0; i < up + 2; i++) s.shifts[i] = rng_next(&rng);
	return s;
}

/* One row of it. */
static void specks_in_row(const Specks *s, int r, int columns, int rows, float *out[2]) {
	const double high = (r + 0.5) / rows * s->up;
	const int line = (int)high;
	const double part = smooth(high - line), norm = 1 / sqrt(part * part + (1 - part) * (1 - part));
	for (int k = 0; k < 2; k++) {
		const double share = (k ? part : 1 - part) * norm, shift = s->shifts[line + k];
		const float *re = &s->parts[0][(size_t)(line + k) * s->across], *im = &s->parts[1][(size_t)(line + k) * s->across];
		for (int c = 0; c < columns; c++) {
			const double along = ((double)c / columns + shift) * s->across;
			const int from = (int)along, a = from % s->across, b = (from + 1) % s->across;
			const double t = smooth(along - from), by = share / sqrt(t * t + (1 - t) * (1 - t));
			out[0][c] = (float)((k ? (double)out[0][c] : 0) + lerp(re[a], re[b], t) * by);
			out[1][c] = (float)((k ? (double)out[1][c] : 0) + lerp(im[a], im[b], t) * by);
		}
	}
}

/* Lets everything ring on after it has stopped: what's there goes on ever fainter, round the loop. */
static void let_ring(Room *room, double tail_length) {
	const double lasts = tail_length * room->columns / 3.4;
	if (lasts < 0.3) return;
	const double keeps = exp(-1 / lasts);
	for (int r = 0; r < room->rows; r++) {
		double ringing = 0;
		/* Once round to know what still rings at the start, then once more to add it. */
		for (int c = 0; c < room->columns * 2; c++) {
			const size_t at = (size_t)r * room->columns + c % room->columns;
			ringing = ringing * keeps + (room->tone[at] + room->gust[at] * 0.3) * (1 - keeps);
			if (c >= room->columns) room->breath[at] += ringing * 0.06;
		}
	}
}

void sound_levels(const Spectrogram *s, const SpectrogramVoice *voices, int count, SoundGrid grid, double seed, uint8_t *levels) {
	Arena *arena = arena_new(); /* for this alone, as it's a good deal */
	const int columns = grid.columns, rows = grid.rows;
	const size_t cells = (size_t)columns * rows;
	Room room = {.arena = arena, .columns = columns, .rows = rows, .tone = arena_alloc(arena, cells * sizeof(float)),
		.breath = arena_alloc(arena, cells * sizeof(float)), .gust = arena_alloc(arena, cells * sizeof(float)),
		.pitch_of_row = arena_alloc(arena, (size_t)rows * sizeof(double)), .spread = s->pitch_stretch * 60, .glow = s->glow_strength,
		.fray = s->fray_strength};
	room.whole_spread = log(1 + room.spread);
	for (int r = 0; r < rows; r++) {
		double height = (r + 0.5) / rows;
		room.pitch_of_row[r] = room.spread < 1e-3 ? height : (exp(height * room.whole_spread) - 1) / room.spread;
	}
	for (int i = 0; i < count; i++) lay_voice(&room, &voices[i], seed);
	let_ring(&room, s->tail_length);
	/* Breath is torn into long flat streaks, gusts into short specks. */
	const Specks streaks = specks_of(arena, seed * 613 + 91, rows, (int)clamp(js_round(42 * grid.aspect), 6, MOST_ACROSS), 230);
	const Specks specks = specks_of(arena, seed * 613 + 92, rows, (int)clamp(js_round(118 * grid.aspect), 6, MOST_ACROSS), 160);
	float *noise[4];
	for (int i = 0; i < 4; i++) noise[i] = arena_alloc(arena, (size_t)columns * sizeof(float));
	const double range = pow(10, 4.7 - 2.6 * s->contrast), gain = range * pow(10, s->brightness * 1.5), top = log(1 + range);
	const double still = 0.0011 * s->noise_strength * s->noise_strength, torn = fmin(s->fray_strength, 2);
	for (int r = 0; r < rows; r++) {
		uint8_t *out = &levels[(size_t)(rows - 1 - r) * columns];
		/* There's always a hum at the very bottom. */
		const double hum = still * (0.25 + 8 * exp(-(double)r / rows / 0.05));
		specks_in_row(&streaks, r, columns, rows, noise);
		specks_in_row(&specks, r, columns, rows, noise + 2);
		for (int c = 0; c < columns; c++) {
			const size_t at = (size_t)r * columns + c;
			const double a = noise[0][c], b = noise[1][c], d = noise[2][c], e = noise[3][c];
			const double air = room.breath[at] + hum, line = room.tone[at];
			/* Smooth at none, and the more it's torn the more of it is in few specks. */
			const double airy = air * lerp(1, a * a + b * b, torn), gusty = room.gust[at] * lerp(1, 0.12 + 0.88 * (d * d + e * e), torn);
			/* Where a line meets noise they add up or cancel out, which frays the line. */
			const double energy = line + airy + gusty + 1.5 * torn * sqrt(line * air) * a;
			const float loudness = energy > 0 ? (float)(log(1 + energy * gain) / top) : 0;
			out[c] = (uint8_t)clamp(floor(((double)loudness - QUIET) / (1 - QUIET) * s->color_steps + 0.5), 0, s->color_steps);
		}
	}
	arena_free(arena);
}
