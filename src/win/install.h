#ifndef INSTALL_H
#define INSTALL_H
#include <stdbool.h>

#include "desktop.h"

/* What Skifte leaves in Windows besides the wallpaper, all for this user only. */

bool install_is_screensaver_file(void); /* whether this is the copy that Windows runs */

/* Whether it starts when the user signs in. */
bool install_startup_get(void);
bool install_startup_set(bool on);

/* Whether it's the chosen screensaver. Turned off, the one from before is chosen again. */
bool install_saver_get(void);
bool install_saver_set(bool on);

/* As the program starts: follows it if it was moved, and brings the screensaver's copy up to
 * date. Turns nothing on. */
void install_refresh(void);

/* Ends the tray and puts everything back as it was before Skifte. Needs com_start. */
enum Restore install_remove(void);

#endif
