#ifndef WORTH_H
#define WORTH_H
#include "settings.h"

/* How well a pattern does on a screen: below 1 there's next to nothing to see, as all but one colour are too
 * faint or it's nearly all empty. It's drawn small to tell, which takes some milliseconds. */
double pattern_worth(const Pattern *pattern, int percent, int screen_w, int screen_h);

/* Whether a pattern goes with Windows being dark or light, on the whole: 1 or more if so, and less the
 * further it is from it. */
double pattern_suits(const Pattern *pattern, int percent, int screen_w, int screen_h, bool dark);

/* As settings_pick_unlike, but it passes over patterns with next to nothing to see. Of a few in a row
 * the best is taken, as there may be no others with these settings. With a `tone`, one that's as light or dark
 * as asked is looked for longer, and matters more. */
Pattern settings_pick_good(const Settings *settings, uint64_t seed, const uint64_t *others, int count, int screen_w,
	int screen_h, uint64_t *used);
/* One of a kind and in colours as settings_for_making has them, unlike the last few if both may be any. The seed is exact. */
Pattern settings_make(const Settings *settings, int kind, int set, uint64_t seed, const Recent *recent, int screen_w, int screen_h,
	uint64_t *used);
/* The same for settings_try. */
Pattern settings_try_good(const Settings *settings, int kind, int set, uint64_t seed, int screen_w, int screen_h,
	uint64_t *used);

/* Whether its colours go once round the middle, so that the last meets the first in a hard line. A random
 * pattern isn't one of these, but a seed, a favourite or a link may be. */
bool pattern_has_seam(const Pattern *pattern);

/* Whether it's so many small cells in colours at random that it looks like static, or like one flat colour
 * from further away. A random pattern isn't one of these either, as long as there are others. */
bool pattern_is_busy(const Pattern *pattern, int percent);

/* Whether it's of a sort that looks out of place as a wallpaper, such as a chequerboard behind a black hole or a
 * mosaic whose colours go round in a spiral. A random pattern isn't one of these, as long as there are others. */
bool pattern_is_odd(const Pattern *pattern);
/* Whether it's good only now and then, such as a few small things on an empty ground: one in five of these is let through. */
bool pattern_is_scarce(const Pattern *pattern);

#endif
