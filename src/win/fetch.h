#ifndef FETCH_H
#define FETCH_H
#include <stdbool.h>
#include <stddef.h>

#include "core/version.h"

/* The only times Skifte goes online: a short link that the user opens, once, and the look for a new
 * version, once a week unless it's turned off. WinHTTP is loaded then and let go after. */
enum Fetch { FETCH_DONE, FETCH_GONE, FETCH_FAILED, FETCH_LARGE };

/* The long link of a short link's id (link_short_id), from linjal.app. Gone if the server doesn't
 * have it: expired, stopped or never made, which Linjal can't tell apart. Failed if it couldn't be
 * asked, or answered something else. Large if it's more than Skifte takes. */
enum Fetch fetch_short_link(const char *id, char *link, size_t room);

/* The newest version released, from github.com, which is told nothing but the program's name. False
 * if it couldn't be found out. */
bool fetch_latest_version(char version[VERSION_ROOM]);

#endif
