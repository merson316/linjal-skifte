#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdbool.h>
#include <stdint.h>

#include "pattern.h"

#define MINUTES_COUNT 8
#define SECONDS_COUNT 4
extern const int MINUTES[MINUTES_COUNT]; /* between wallpapers, to choose from */
extern const int SECONDS[SECONDS_COUNT]; /* between pictures of the screensaver */

typedef struct {
	int wallpaper_minutes, saver_seconds;
	uint32_t kinds, sets; /* which are used: a bit for each, by its number */
	bool made_up;         /* colours made up as well as from the sets */
	bool paused;
} Settings;

Settings settings_default(void);

/* Puts back the default of whatever can't be so, as when the file was changed by hand. */
void settings_fix(Settings *settings);

/* A random pattern of the kinds and colours wanted. `used` is the seed it came from, which
 * gives the same one again (with the same settings). */
Pattern settings_pick(const Settings *settings, uint32_t seed, uint32_t *used);

#endif
