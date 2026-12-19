#ifndef COM_H
#define COM_H
#include <stdbool.h>

#include "app.h"

/* COM, loaded only when it's first asked for so that the tray process never carries it. */
bool com_start(void); /* once for each thread that uses it */
HRESULT com_create(const CLSID *what, const IID *as, void **made);
void com_free(void *memory);

#endif
