#include "kinds.h"

Engraving engraving_default(void) { return (Engraving){0}; }
void engraving_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }
enum LinkRead engraving_from(const Members *top, Pattern *p) { (void)top, (void)p; return LINK_READ; }
void engraving_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
