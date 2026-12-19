#include "settings.h"

#include "num.h"

const int MINUTES[MINUTES_COUNT] = {1, 5, 15, 30, 60, 240, 720, 1440};
const int SECONDS[SECONDS_COUNT] = {10, 30, 60, 300};

#define ALL(count) ((1u << (count)) - 1)

Settings settings_default(void) {
	return (Settings){60, 30, ALL(KIND_COUNT), ALL(SET_COUNT), false, false};
}

static bool among(const int *list, int count, int value) {
	for (int i = 0; i < count; i++)
		if (list[i] == value) return true;
	return false;
}

void settings_fix(Settings *s) {
	Settings usual = settings_default();
	if (!among(MINUTES, MINUTES_COUNT, s->wallpaper_minutes))
		s->wallpaper_minutes = usual.wallpaper_minutes;
	if (!among(SECONDS, SECONDS_COUNT, s->saver_seconds)) s->saver_seconds = usual.saver_seconds;
	s->kinds &= usual.kinds;
	s->sets &= usual.sets;
	if (!s->kinds) s->kinds = usual.kinds;
	if (!s->sets && !s->made_up) s->sets = usual.sets;
}

/* Which colours a seed gives when they may be made up: a set's number, or SET_COUNT for that. */
static int colors_of(const Settings *s, uint32_t seed) {
	Rng rng = rng_make((double)seed * 7001 + 3);
	int wanted = 0, choices[SET_COUNT + 1];
	for (int i = 0; i < SET_COUNT; i++)
		if (s->sets >> i & 1) choices[wanted++] = i;
	choices[wanted++] = SET_COUNT;
	return choices[(int)(rng_next(&rng) * wanted)];
}

Pattern settings_pick(const Settings *settings, uint32_t seed, uint32_t *used) {
	Settings s = *settings;
	settings_fix(&s);
	for (Rng rng = rng_make(seed);; seed = (uint32_t)(rng_next(&rng) * 4294967296.0)) {
		Pattern p = pattern_random(seed);
		int choice = s.made_up ? colors_of(&s, seed) : p.set;
		bool made_up = choice == SET_COUNT;
		if (!(s.kinds >> p.kind & 1) || (!made_up && !(s.sets >> p.set & 1))) continue;
		/* A seed comes with one set of the twelve. Holding made up colours to one of them too
		 * gives them the same chance as each set that's wanted. */
		if (s.made_up && p.set != (made_up ? 0 : choice)) continue;
		if (made_up) {
			p.set = SET_COUNT;
			p.color_count = 4;
			pattern_made_up_colors(seed, p.colors);
		}
		*used = seed;
		return p;
	}
}
