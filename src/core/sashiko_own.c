#include "kinds.h"
#include "own.h"

Sashiko sashiko_default(void) { return (Sashiko){0}; }

void sashiko_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }

enum LinkRead sashiko_from(const Members *top, Pattern *p) {
	(void)top, (void)p;
	return LINK_READ;
}

void sashiko_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
