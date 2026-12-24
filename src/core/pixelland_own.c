#include "kinds.h"

PixelLand pixel_land_default(void) { return (PixelLand){0}; }
void pixel_land_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) { (void)p, (void)thrown, (void)rng, (void)in_set; }
enum LinkRead pixel_land_from(const Members *top, Pattern *p) { (void)top, (void)p; return LINK_READ; }
void pixel_land_put(Writer *w, const Pattern *p) { (void)w, (void)p; }
