#ifndef SPECTROGRAM_H
#define SPECTROGRAM_H
#include "basics.h"

/* What only Spectrogram goes by (SpectrogramSchema in Linjal's schema.ts). */
enum SpectrogramStyle { SPECTROGRAM_VOICE, SPECTROGRAM_BIRDSONG, SPECTROGRAM_WHALE, SPECTROGRAM_DRUMS, SPECTROGRAM_STRINGS, SPECTROGRAM_RADIO };
/* In the order Linjal has them; a beat, a hiss and data are noises, with no line to bend. */
enum SpectrogramSound { SOUND_CALL, SOUND_VOICE, SOUND_GLIDE, SOUND_STRING, SOUND_BEAT, SOUND_HISS, SOUND_SIGNAL, SOUND_DATA, SOUNDS };
enum SpectrogramCurve { CURVE_LEVEL, CURVE_ARCH, CURVE_SLIDE, CURVE_HOOK, CURVE_WAVE, CURVE_SONG, CURVES };
enum SoundDrawn { SOUND_CELLS, SOUND_LINES, SOUND_DOTS };
enum { MOST_VOICES = 40, MOST_LANES = 8, MOST_SOUND_STEPS = 24 };

typedef struct {
	char id[ID_ROOM];
	int sound, curve; /* enums */
	double x, y, length, bend, wobble, wobble_pace, echoes, echo_fade, resonance, breath, reach, repeats, repeat_gap, thickness, strength;
} SpectrogramVoice;

typedef struct {
	char id[ID_ROOM];
	double at, fade, strength;
} SpectrogramSweep;

typedef struct {
	bool deals_voices; /* the seed puts the sounds in: then `voices` aren't heard */
	bool is_round;
	int drawn_as;      /* enum SoundDrawn */
	int voice_count, sweep_count;
	double round_size, hole_size, lane_count, pitch_stretch, cell_stretch, color_steps, contrast, brightness, glow_strength,
		fray_strength, tail_length, noise_strength;
	SpectrogramVoice voices[MOST_VOICES];
	SpectrogramSweep sweeps[MOST_LOTS];
} Spectrogram;

#endif
