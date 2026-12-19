#ifndef SELF_TEST_H
#define SELF_TEST_H
#include <wchar.h>

/* Tries what can only be tried on Windows, in whatever %LOCALAPPDATA% is. Gives 0, or the line
 * of self_test.c where something was wrong. */
int self_test(const wchar_t *part);

#endif
