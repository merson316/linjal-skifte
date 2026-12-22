#ifndef SWATCH_H
#define SWATCH_H
#include <stdint.h>

/* Four colours that stand for a picture, as 0xrrggbb: first the one there's most of, for the
 * background, and then others that differ from it and each other, away from it in lightness. The
 * pixels are four bytes each: blue, green, red and one that isn't looked at. */
void swatch_of(const uint8_t *pixels, int count, uint32_t out[4]);

#endif
