#include "kinds.h"

Scanlines scanlines_default(void) { return (Scanlines){0}; }
void scanlines_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }
enum LinkRead scanlines_from(const Members *top, Pattern *p) { (void)top, (void)p; return LINK_READ; }
void scanlines_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
