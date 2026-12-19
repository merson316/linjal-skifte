#ifndef DIALOG_H
#define DIALOG_H
#include "app.h"

/* Shows the settings until they're closed. `owner` is Windows' own dialog, or NULL. */
int dialog_run(HINSTANCE instance, HWND owner);

#endif
