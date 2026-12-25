#include <math.h>
#include <string.h>

#include "color.h"
#include "kinds.h"
#include "spectrogram_parts.h"

/* What a Spectrogram is given: its settings, what a random throw makes, and its part of a link. What each style sounds like
 * is in spectrogram_voices.c. Linjal's patternSpectrogramLook.ts. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define SHARE(name, field) PLAIN(name, field, 0, 1)

/* All in the order that Linjal's schema has them in. None is thrown by itself: a throw is a whole look. */
#define HELD Spectrogram
static const Own LOOK[] = {
	PLAIN("roundSize", round_size, 0.3, 2.5),
	PLAIN("holeSize", hole_size, 0, 0.9),
	WHOLE("laneCount", lane_count, 1, MOST_LANES),
	SHARE("pitchStretch", pitch_stretch),
	PLAIN("cellStretch", cell_stretch, 0.5, 12),
	WHOLE("colorSteps", color_steps, 2, MOST_SOUND_STEPS),
	SHARE("contrast", contrast),
	PLAIN("brightness", brightness, -1, 1),
	PLAIN("glowStrength", glow_strength, 0, 3),
	PLAIN("frayStrength", fray_strength, 0, 2),
	PLAIN("tailLength", tail_length, 0, 0.5),
	SHARE("noiseStrength", noise_strength),
};
#undef HELD
#define HELD SpectrogramVoice
static const Own VOICE[] = {
	SHARE("x", x),
	SHARE("y", y),
	PLAIN("length", length, 0.005, 1),
	PLAIN("bend", bend, -3, 3),
	SHARE("wobble", wobble),
	PLAIN("wobblePace", wobble_pace, 0.2, 12),
	WHOLE("echoes", echoes, 1, 60),
	SHARE("echoFade", echo_fade),
	SHARE("resonance", resonance),
	SHARE("breath", breath),
	PLAIN("reach", reach, 0.01, 2),
	WHOLE("repeats", repeats, 1, 64),
	PLAIN("repeatGap", repeat_gap, 0, 0.95),
	PLAIN("thickness", thickness, 0.3, 8),
	PLAIN("strength", strength, 0, 2),
};
#undef HELD
#define HELD SpectrogramSweep
static const Own SWEEP[] = {
	PLAIN("at", at, -100, 100),
	SHARE("fade", fade),
	SHARE("strength", strength),
};
#undef HELD

#define GROUP(list) {"spectrogram.", list, sizeof list / sizeof *list}
static const OwnGroup OWN_LOOK = GROUP(LOOK), OWN_VOICE = GROUP(VOICE);
static const char *const SOUND_NAMES[SOUNDS] = {"call", "voice", "glide", "string", "beat", "hiss", "signal", "data"};
static const char *const CURVE_NAMES[CURVES] = {"level", "arch", "slide", "hook", "wave", "song"};
static const char *const DRAWN_NAMES[] = {"cells", "lines", "dots"}, *const LAYOUT_NAMES[] = {"straight", "round"};

const SpectrogramVoice USUAL_VOICE = {.curve = CURVE_ARCH, .x = 0.5, .y = 0.8, .length = 0.3, .bend = 0.4, .wobble_pace = 2, .echoes = 1,
	.echo_fade = 0.4, .resonance = 0.7, .breath = 0.3, .reach = 0.4, .repeats = 1, .repeat_gap = 0.4, .thickness = 1, .strength = 1};
static const SpectrogramSweep USUAL_SWEEP = {.id = "s1", .fade = 0.45, .strength = 0.8};

static const OwnList VOICES = {"voices", offsetof(Spectrogram, voices), offsetof(Spectrogram, voice_count), sizeof(SpectrogramVoice), MOST_VOICES,
	&USUAL_VOICE, GROUP(VOICE), "sound", offsetof(SpectrogramVoice, sound), SOUND_NAMES, SOUNDS, 0};
static const OwnList SWEEPS = {"sweeps", offsetof(Spectrogram, sweeps), offsetof(Spectrogram, sweep_count), sizeof(SpectrogramSweep), MOST_LOTS,
	&USUAL_SWEEP, GROUP(SWEEP), NULL, 0, NULL, 0, 0};

/* How a style sounds in the room it's in, which a throw and a link that doesn't say bring along. */
static void take_room(Spectrogram *s, int style) {
	static const uint8_t ROOMS[][2] = {{4, 15}, {3, 25}, {20, 40}, {3, 10}, {12, 15}, {0, 70}}; /* in hundredths */
	s->tail_length = ROOMS[style][0] / 100.0;
	s->noise_strength = ROOMS[style][1] / 100.0;
}

Spectrogram spectrogram_default(void) {
	Spectrogram s = {.deals_voices = true, .sweep_count = 1, .sweeps = {USUAL_SWEEP}, .round_size = 0.92, .hole_size = 0.28, .lane_count = 1,
		.cell_stretch = 1, .color_steps = 14, .contrast = 0.5, .glow_strength = 1, .fray_strength = 1};
	take_room(&s, SPECTROGRAM_VOICE);
	return s;
}

/* --- Thrown at random --- */

/* The ground, then from the quietest to the loudest. */
static const struct {
	int count;
	uint32_t colors[6];
} INKS[] = {
	{6, {0x05030f, 0x2b0f4d, 0x8a1f63, 0xe2553a, 0xfbb03c, 0xfff6cf}}, /* Furnace */
	{5, {0x030a14, 0x08304a, 0x0d6f86, 0x4fc1ae, 0xe9fbd8}},           /* Deep water */
	{5, {0x07060d, 0x1f2358, 0x4b56c9, 0xa9b8ff, 0xffffff}},           /* Night call */
	{5, {0x0a0406, 0x4d0d1f, 0xc2262e, 0xff8a2b, 0xfff3b0}},           /* Red heat */
	{5, {0xf3ecdc, 0xd9cdb8, 0x8c8378, 0x3a3634, 0x121113}},           /* Soot on paper */
	{6, {0x04070c, 0x0b2b4f, 0x126b8f, 0x27c07d, 0xf2e85c, 0xfffbe0}}, /* Dial */
};

/* In the colours it's to have: what's loud is what stands out most from the ground, so they're put in that order. */
static void put_quiet_first(Pattern *p) {
	const double ground = color_lightness(p->colors[0]);
	for (int i = 2; i < p->color_count; i++)
		for (int k = i; k > 1; k--) {
			const Rgba one = p->colors[k], before = p->colors[k - 1];
			if (fabs(color_lightness(one) - ground) >= fabs(color_lightness(before) - ground)) break;
			p->colors[k] = before;
			p->colors[k - 1] = one;
		}
}

/* Rounded to thousandths, as every number that a look is thrown is. */
static double among(Rng *rng, double from, double to) { return js_round((from + rng_next(rng) * (to - from)) * 1000) / 1000; }
static bool chance(Rng *rng, double share) { return rng_next(rng) < share; }

void spectrogram_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	(void)thrown;
	/* The styles as often as each is thrown. */
	static const uint8_t STYLES[] = {SPECTROGRAM_VOICE, SPECTROGRAM_VOICE, SPECTROGRAM_VOICE, SPECTROGRAM_BIRDSONG, SPECTROGRAM_BIRDSONG,
		SPECTROGRAM_BIRDSONG, SPECTROGRAM_WHALE, SPECTROGRAM_WHALE, SPECTROGRAM_WHALE, SPECTROGRAM_DRUMS, SPECTROGRAM_DRUMS,
		SPECTROGRAM_STRINGS, SPECTROGRAM_STRINGS, SPECTROGRAM_RADIO};
	Spectrogram *s = &p->spectrogram;
	Rng own = rng_make(floor(rng_next(rng) * 1e9));
	p->variant = STYLES[pick_by(rng_next(&own), sizeof STYLES)];
	const int inks = chance(&own, 0.92) ? pick_by(rng_next(&own), sizeof INKS / sizeof *INKS) : -1;
	if (in_set) {
		put_quiet_first(p);
	} else if (inks >= 0) {
		p->set = SET_ITS_OWN;
		memset(p->colors, 0, sizeof p->colors);
		p->color_count = INKS[inks].count;
		for (int i = 0; i < p->color_count; i++) {
			uint32_t hex = INKS[inks].colors[i];
			p->colors[i] = (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255};
		}
	}
	s->drawn_as = pick_by(rng_next(&own), 7) - 4; /* cells five times in seven */
	if (s->drawn_as < 0) s->drawn_as = SOUND_CELLS;
	s->is_round = chance(&own, 0.22);
	const bool is_coarse = s->drawn_as == SOUND_CELLS && !s->is_round && chance(&own, 0.14);
	if (s->is_round) s->lane_count = 1 + (pick_by(rng_next(&own), 4) == 3);
	else if (chance(&own, p->variant <= SPECTROGRAM_BIRDSONG ? 0.34 : 0.14)) s->lane_count = 2 + pick_by(rng_next(&own), 3);
	double sizes[3];
	for (int i = 0; i < 3; i++) sizes[i] = among(&own, (const uint8_t[]){3, 5, 6}[i], (const uint8_t[]){5, 8, 9}[i]);
	p->size = js_round((is_coarse ? among(&own, 9, 15) : sizes[s->drawn_as]) * 2) / 2;
	take_room(s, p->variant);
	s->round_size = chance(&own, 0.7) ? 0.92 : among(&own, 1.1, 1.7);
	s->hole_size = among(&own, 0.12, 0.42);
	if (is_coarse) s->cell_stretch = 2 + pick_by(rng_next(&own), 3);
	if (chance(&own, 0.14)) s->pitch_stretch = among(&own, 0.2, 0.6);
}

/* --- In a link --- */

enum LinkRead spectrogram_from(const Members *top, Pattern *p) {
	Reader r;
	Members m, item;
	Spectrogram *s = &p->spectrogram;
	take_room(s, p->variant);
	/* Linjal takes null and a list for one that says nothing. */
	if (!member(top, "spectrogram", &r) || read_word(&r, "null") || next_is(&r, '[')) return LINK_READ;
	int layout = 0;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_LOOK, s) || !flag_of(&m, "dealsVoices", &s->deals_voices)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "drawnAs", DRAWN_NAMES, 3, &s->drawn_as);
	if (read == LINK_READ) read = name_of(&m, "layout", LAYOUT_NAMES, 2, &layout);
	s->is_round = layout;
	if (read == LINK_READ) read = lists_from(&m, &VOICES, 1, s);
	if (read == LINK_READ) read = lists_from(&m, &SWEEPS, 1, s);
	if (read != LINK_READ || !s->voice_count) return read;
	/* Each voice has a second choice. */
	char id[ID_ROOM];
	bool more;
	member(&m, "voices", &r);
	next_is(&r, '[');
	for (int i = 0; i < s->voice_count && read == LINK_READ; i++) {
		next_item(&r, i == 0, &item, id, &more);
		read = name_of(&item, "curve", CURVE_NAMES, CURVES, &s->voices[i].curve);
	}
	return read;
}

void spectrogram_put(Writer *w, const Pattern *p) {
	const Spectrogram *s = &p->spectrogram;
	put(w, ",\"spectrogram\":{\"dealsVoices\":%s,\"voices\":[", s->deals_voices ? "true" : "false");
	for (int i = 0; i < s->voice_count; i++) {
		const SpectrogramVoice *one = &s->voices[i];
		put(w, "%s{\"id\":\"%s\",\"sound\":\"%s\",\"curve\":\"%s\"", i ? "," : "", one->id, SOUND_NAMES[one->sound], CURVE_NAMES[one->curve]);
		put_own(w, &OWN_VOICE, one, ",");
		put(w, "}");
	}
	put(w, "],\"drawnAs\":\"%s\",\"layout\":\"%s\"", DRAWN_NAMES[s->drawn_as], LAYOUT_NAMES[s->is_round]);
	put_own(w, &OWN_LOOK, s, ",");
	put_lists(w, &SWEEPS, 1, s, ",");
	put(w, "}");
}
