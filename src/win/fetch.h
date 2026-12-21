#ifndef FETCH_H
#define FETCH_H
#include <stddef.h>

/* The only time Skifte goes online: a short link that the user opens, once. WinHTTP is loaded then
 * and let go after. */
enum Fetch { FETCH_DONE, FETCH_GONE, FETCH_FAILED };

/* The long link of a short link's id (link_short_id), from linjal.app. Gone if the server doesn't
 * have it: expired, stopped or never made, which Linjal can't tell apart. Failed if it couldn't be
 * asked, or answered something else. */
enum Fetch fetch_short_link(const char *id, char *link, size_t room);

#endif
