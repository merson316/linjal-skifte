#ifndef STORE_H
#define STORE_H
#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>

#include "core/settings.h"

/* What's kept between runs, in two INI files under %LOCALAPPDATA%\Skifte. */

#define PATH_ROOM 1024

/* A path in the data folder, which is made if it isn't there. */
bool store_path(const wchar_t *name, wchar_t path[PATH_ROOM]);

bool store_exists(void); /* whether settings have ever been saved */
Settings store_load(void);
bool store_save(const Settings *settings);

int64_t store_now(void);         /* seconds, UTC */
int64_t store_last_change(void); /* 0 if there's been none */
void store_set_last_change(int64_t when);

/* Values by name: what each monitor shows, and what was there before Skifte. Text that isn't
 * kept is empty. */
void store_get(const wchar_t *section, const wchar_t *name, wchar_t value[PATH_ROOM]);
bool store_set(const wchar_t *section, const wchar_t *name, const wchar_t *value);

bool store_seed(const wchar_t *monitor, uint32_t *seed);
void store_set_seed(const wchar_t *monitor, uint32_t seed);
uint32_t store_new_seed(void);

#endif
