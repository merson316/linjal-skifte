#ifndef SAVER_H
#define SAVER_H
#include "app.h"

/* Runs as a screensaver: over every monitor, or inside `preview` if it's a window. */
int saver_run(HINSTANCE instance, HWND preview);

#endif
