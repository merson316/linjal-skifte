#ifndef DESKTOP_H
#define DESKTOP_H
#include <stdbool.h>

/* The wallpaper. All but desktop_is_busy need com_start first. */

/* Keeps what's on the desktop now, so that Remove can put it back. Only the first time: after
 * that what's there is Skifte's own. */
bool desktop_backup(void);

enum Restore { RESTORED, RESTORED_NOT_SPOTLIGHT, RESTORE_FAILED };
/* Leaves pictures that the user has chosen since alone. Fails if the earlier ones are lost. */
enum Restore desktop_restore(void);

/* Deletes the pictures kept and drawn, but for any that the desktop now shows. */
void desktop_forget(void);

/* Draws and sets a wallpaper for each monitor: new patterns, or the ones it has over again (for
 * when its size has changed; then pictures that the user has chosen since are left alone). True
 * if any was set; the others keep what they had. */
bool desktop_render(bool same);

/* Whether any monitor shows a picture drawn here. */
bool desktop_shows_ours(void);

/* Whether a full-screen program or a presentation would be disturbed. */
bool desktop_is_busy(void);

#endif
