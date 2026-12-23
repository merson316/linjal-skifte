#include "kinds.h"
#include "own.h"

OneLine one_line_default(void) { return (OneLine){0}; }

void one_line_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }

enum LinkRead one_line_from(const Members *top, Pattern *p) {
	(void)top, (void)p;
	return LINK_READ;
}

void one_line_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
