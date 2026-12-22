#ifndef LOCK_H
#define LOCK_H
#include <stdbool.h>

#include "desktop.h"

/* The lock screen's picture. Both need com_start first, and work for this user only, without an
 * administrator. */

/* Draws another pattern for it, as the settings say. What was there before the first one is kept. */
bool lock_next(void);

/* Draws the same one again if it's to look otherwise now, as at night. */
bool lock_again(void);

/* Puts back what was there before Skifte, unless the user has chosen another picture since. */
enum Restore lock_restore(void);

/* Makes what was there before into a picture that the user can open, as it couldn't be put back. */
void lock_keep_picture(void);

#endif
