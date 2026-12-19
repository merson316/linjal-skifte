#ifndef APP_H
#define APP_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#define APP_NAME L"Skifte"
#define IDI_APP 1

/* What the program runs as, by how it was started (see main.c). Each gives its exit code. */
enum { EXIT_DONE, EXIT_FAILED, EXIT_USAGE };

#endif
