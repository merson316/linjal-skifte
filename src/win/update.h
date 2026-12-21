#ifndef UPDATE_H
#define UPDATE_H
#include <stdbool.h>
#include <stdint.h>

#include "core/version.h"

/* Says when there's a new version; getting it is left to the user. */

/* The newer version that was found, if there's one and the user wants to know. */
bool update_known(char version[VERSION_ROOM]);

/* Whether it's time to look for one. If so, it's taken as begun, and next due in a day should it fail. */
bool update_due(int64_t now);

/* Looks for a version newer than the one given, and keeps it. False if it couldn't be found out;
 * `fresh` if it's one that wasn't known before. */
bool update_look(const char *than, bool *fresh);

/* Opens the page to get it from. */
bool update_open_page(void);

#endif
