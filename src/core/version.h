#ifndef VERSION_H
#define VERSION_H
#include <stdbool.h>
#include <stdint.h>

#define VERSION_ROOM 16

/* The version in the address of a release on GitHub, which ends in "/releases/tag/v1.4". False if
 * it's another address, or the release's name isn't two or three numbers. */
bool version_of_release(const char *address, char version[VERSION_ROOM]);

/* Whether one version comes after another. False if either isn't one. */
bool version_is_newer(const char *version, const char *than);

/* Whether it's a week since the last look for a new version, in seconds. */
bool version_check_due(int64_t last, int64_t now);
int64_t version_check_failed(int64_t now); /* what to keep as the last if it failed: a day to go */

#endif
