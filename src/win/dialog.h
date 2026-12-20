#ifndef DIALOG_H
#define DIALOG_H
#include "app.h"
#include "desktop.h"

/* Says what couldn't be put back of the lock screen, if anything. */
void tell_lock_screen(HWND owner, enum Restore restored);

/* Shows the settings until they're closed. `owner` is Windows' own dialog, or NULL. */
int dialog_run(HINSTANCE instance, HWND owner);

#endif
