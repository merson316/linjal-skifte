#include "kinds.h"

City city_default(void) { return (City){0}; }
void city_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }
enum LinkRead city_from(const Members *top, Pattern *p) { (void)top, (void)p; return LINK_READ; }
void city_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
