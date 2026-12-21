#ifndef LINK_H
#define LINK_H
#include <stdbool.h>
#include <stddef.h>

#include "pattern.h"

#define LINK_ROOM 1300

/* A link that opens a pattern on Linjal's own page. The pattern is in the link itself, after the #,
 * which browsers don't send to the site, so nothing is kept anywhere and the link doesn't expire.
 * It's as drawn on a screen of this size, with everything in it larger or smaller by a percentage.
 * False if it can't be made. */
bool link_make(const Pattern *pattern, int percent, int screen_w, int screen_h, char link[LINK_ROOM]);

/* The pattern in such a link, from Skifte or Linjal's page, with words around it or not. */
bool link_read(const char *link, Pattern *pattern);

/* A short link to a pattern, linjal.app/p/<id>, keeps the pattern on Linjal's server: its id in
 * the text given, if there's one. */
#define LINK_SHORT_ID 12
bool link_short_id(const char *text, char id[LINK_SHORT_ID + 1]);

/* The long link of what the server answers for a short link's id. */
bool link_from_short(const char *answer, char *link, size_t room);

#endif
