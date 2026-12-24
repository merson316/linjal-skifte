#ifndef LINK_H
#define LINK_H
#include <stdbool.h>
#include <stddef.h>

#include "pattern.h"

#define LINK_ROOM 53500 /* most are under 2,000; a heat map with many places or a land full of things drawn between is longer */

/* A link that opens a pattern on Linjal's own page. The pattern is in the link itself, after the #,
 * which browsers don't send to the site, so nothing is kept anywhere and the link doesn't expire.
 * It's as drawn on a screen of this size, with everything in it larger or smaller by a percentage.
 * False if it can't be made. */
bool link_make(const Pattern *pattern, int percent, int screen_w, int screen_h, char link[LINK_ROOM]);

/* Linjal's links say which version of its patterns they were made for ("v"), and Linjal draws each
 * as that version did. Skifte draws as the version in tests/ref/PIN does, and reads links up to a
 * newer one by taking each later version's change back (docs/following-linjal.md). */
#define LINK_VERSION_FOLLOWED 11 /* Linjal's at tests/ref/PIN; Skifte's own links say it */
#define LINK_VERSION_READ 11     /* the newest that Skifte reads */

/* Newer: a later version, or a kind, style or other name that Skifte doesn't know, which it
 * doesn't guess at. Other: a grid of patterns, or one with more in it than Skifte takes. */
enum LinkRead { LINK_READ, LINK_NOT, LINK_NEWER, LINK_OTHER };

/* The pattern in such a link, from Skifte or Linjal's page, with words around it or not. */
enum LinkRead link_read_how(const char *link, Pattern *pattern);
bool link_read(const char *link, Pattern *pattern); /* read, or not */

/* A short link to a pattern, linjal.app/p/<id>, keeps the pattern on Linjal's server: its id in
 * the text given, if there's one. */
#define LINK_SHORT_ID 12
bool link_short_id(const char *text, char id[LINK_SHORT_ID + 1]);

/* The long link of what the server answers for a short link's id: any that link_read_how knows for a
 * link, if it can be drawn or not. */
bool link_from_short(const char *answer, char *link, size_t room);

#endif
