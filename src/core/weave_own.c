#include "kinds.h"
#include "own.h"

Weave weave_default(void) { return (Weave){0}; }

void weave_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }

enum LinkRead weave_from(const Members *top, Pattern *p) {
	(void)top, (void)p;
	return LINK_READ;
}

void weave_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
