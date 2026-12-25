#ifndef SPECTROGRAM_PARTS_H
#define SPECTROGRAM_PARTS_H
#include "scene_parts.h"

/* What the files of a Spectrogram share. */

static inline double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }
static inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
static inline double smooth(double share) {
	double t = clamp(share, 0, 1);
	return t * t * (3 - 2 * t);
}

/* How far into its turn a setting that moves is, from 0 to just under 1: a whole turn is none at all. In pixel_screen.c. */
double turn_of(double shift);

/* A voice as it is when nothing is said of it. */
extern const SpectrogramVoice USUAL_VOICE;

/* The sounds a seed puts in, each lane its own: how many. */
int spectrogram_deal(const Pattern *p, SpectrogramVoice voices[MOST_VOICES]);

typedef struct {
	int columns, rows;
	double aspect; /* how many times as wide as it's tall what's drawn is, so specks are as long in any picture */
} SoundGrid;

/* How many times over the cells of a grid are gone through, about, to lay these voices in it. */
double sound_load(const SpectrogramVoice *voices, int count, double columns, double rows, double glow);
/* How loud each pitch is at each moment, in steps from 0, the ground's: a row at a time from the top. */
void sound_levels(const Spectrogram *s, const SpectrogramVoice *voices, int count, SoundGrid grid, double seed, uint8_t *levels);

#endif
