#include "kinds.h"

Guilloche guilloche_default(void) { return (Guilloche){0}; }
void guilloche_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }
enum LinkRead guilloche_from(const Members *top, Pattern *p) { (void)top, (void)p; return LINK_READ; }
void guilloche_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
