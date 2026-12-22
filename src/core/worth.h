#ifndef WORTH_H
#define WORTH_H
#include "settings.h"

/* How well a pattern does on a screen: below 1 there's next to nothing to see, as all but one colour are too
 * faint or it's nearly all empty. It's drawn small to tell, which takes some milliseconds. */
double pattern_worth(const Pattern *pattern, int percent, int screen_w, int screen_h);

/* As settings_pick_unlike, but it passes over patterns with next to nothing to see. Of a few in a row
 * the best is taken, as there may be no others with these settings. */
Pattern settings_pick_good(const Settings *settings, uint64_t seed, const uint64_t *others, int count, int screen_w,
	int screen_h, uint64_t *used);
/* The same for settings_try. */
Pattern settings_try_good(const Settings *settings, int kind, int set, uint64_t seed, int screen_w, int screen_h,
	uint64_t *used);

#endif
