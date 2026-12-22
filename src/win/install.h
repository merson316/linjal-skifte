#ifndef INSTALL_H
#define INSTALL_H
#include <stdbool.h>
#include <stddef.h>

#include "desktop.h"

/* What Skifte leaves in Windows besides the wallpaper, for this user only but for the screensaver's file. */

bool install_is_screensaver_file(void); /* whether this is the copy that Windows runs */

/* Whether this file is in the temporary folder, as when it's run from inside a zip. Windows clears
 * that folder, so it can't be started from there later. */
bool install_is_temporary(void);

/* Whether it starts when the user signs in. Can't be turned on from a temporary file. */
bool install_startup_get(void);
bool install_startup_set(bool on);
#define AT_SIGN_IN L"--at-sign-in" /* how Windows starts it then */
bool install_is_same_path(const wchar_t *a, const wchar_t *b);

/* The screensaver is a copy of the program in Windows' system folder, beside Windows' own. Only an
 * administrator can write there, so Windows asks for approval when it's put there, brought up to
 * date or taken away; which screensaver is chosen is this user's own setting and needs none.
 * Other users of the PC share the copy, and lose it too if one of them has it taken away. */

/* Where the copy is. */
bool install_saver_path(wchar_t *path, int room);

/* Copies this program there or deletes the copy. Only works in a process that was approved. */
bool install_saver_file(bool there);

/* Whether the copy is there but isn't this version. */
bool install_saver_is_old(void);

/* Whether it's the chosen screensaver. Turned on, the copy is made or brought up to date. Turned
 * off, the one from before is chosen again; the copy may stay if the user doesn't approve. */
bool install_saver_get(void);
bool install_saver_set(bool on);

/* As the program starts: follows it if it was moved, and gives up a screensaver's copy in the data
 * folder, where it was at first. Turns nothing on and never asks for approval. */
void install_refresh(void);

/* Ends the tray and puts everything back as it was before Skifte. Needs com_start. */
enum Restore install_remove(enum Restore *lock_screen);

#endif
