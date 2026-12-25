#ifndef SPECTROGRAM_H
#define SPECTROGRAM_H
#include "basics.h"

/* What only Spectrogram goes by (SpectrogramSchema in Linjal's schema.ts). */
enum SpectrogramStyle { SPECTROGRAM_VOICE, SPECTROGRAM_BIRDSONG, SPECTROGRAM_WHALE, SPECTROGRAM_DRUMS, SPECTROGRAM_STRINGS, SPECTROGRAM_RADIO };

typedef struct {
	double strength;
} Spectrogram;

#endif
