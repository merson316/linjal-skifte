#ifndef LINK_H
#define LINK_H
#include <stdbool.h>

#include "pattern.h"

#define LINK_ROOM 1024

/* A link that opens a pattern on Linjal's own page. The pattern is in the link itself, after the #,
 * which browsers don't send to the site, so nothing is kept anywhere and the link doesn't expire.
 * It's as drawn on a screen of this size, with everything in it larger or smaller by a percentage.
 * False if it can't be made. */
bool link_make(const Pattern *pattern, int percent, int screen_w, int screen_h, char link[LINK_ROOM]);

#endif
