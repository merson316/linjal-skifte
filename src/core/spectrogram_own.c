#include "kinds.h"

Spectrogram spectrogram_default(void) { return (Spectrogram){0}; }
void spectrogram_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }
enum LinkRead spectrogram_from(const Members *top, Pattern *p) { (void)top, (void)p; return LINK_READ; }
void spectrogram_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
