#include "kinds.h"

Botanical botanical_default(void) { return (Botanical){0}; }
void botanical_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }
enum LinkRead botanical_from(const Members *top, Pattern *p) { (void)top, (void)p; return LINK_READ; }
void botanical_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
