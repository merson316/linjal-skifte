#include "kinds.h"
#include "own.h"

Ridgelines ridgelines_default(void) { return (Ridgelines){0}; }

void ridgelines_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }

enum LinkRead ridgelines_from(const Members *top, Pattern *p) {
	(void)top, (void)p;
	return LINK_READ;
}

void ridgelines_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
