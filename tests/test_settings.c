#include "core/settings.h"

#include <string.h>

#include "check.h"

static bool same(Pattern a, Pattern b) { return memcmp(&a, &b, sizeof a) == 0; }

static void puts_back_defaults(void) {
	const int wrong[] = {0, -5, 7, 100000};
	for (int i = 0; i < 4; i++) {
		Settings s = settings_default();
		s.wallpaper_minutes = wrong[i];
		s.saver_seconds = wrong[i];
		settings_fix(&s);
		CHECK(s.wallpaper_minutes == 60 && s.saver_seconds == 30);
	}
	Settings s = settings_default();
	s.kinds = s.sets = 0;
	settings_fix(&s);
	CHECK(s.kinds == (1u << KIND_COUNT) - 1 && s.sets == (1u << SET_COUNT) - 1);
	s.kinds = 0xffff0001u;
	settings_fix(&s);
	CHECK(s.kinds == 1);
	s.kinds = 0xffff0000u;
	settings_fix(&s);
	CHECK(s.kinds == (1u << KIND_COUNT) - 1);
}

static void keeps_what_is_allowed(void) {
	Settings s = {1440, 300, 1u << K_WAVES, 0, true, true}, before = s;
	settings_fix(&s);
	CHECK(s.wallpaper_minutes == before.wallpaper_minutes && s.saver_seconds == before.saver_seconds);
	CHECK(s.kinds == before.kinds && s.made_up && s.paused);
	CHECK(s.sets == 0); /* no sets is fine with colours made up */
}

static void picks_as_linjal_by_default(void) {
	Settings s = settings_default();
	for (uint32_t seed = 0; seed < 500; seed++) {
		uint32_t used;
		CHECK(same(settings_pick(&s, seed, &used), pattern_random(seed)) && used == seed);
	}
}

static void picks_only_what_is_wanted(void) {
	Settings s = settings_default();
	s.kinds = 1u << K_RINGS;
	s.sets = 1u << 3;
	for (uint32_t seed = 0; seed < 200; seed++) {
		uint32_t used, again;
		Pattern p = settings_pick(&s, seed, &used);
		CHECK(p.kind == K_RINGS && p.set == 3);
		CHECK(same(settings_pick(&s, used, &again), p) && again == used);
	}
}

static void makes_up_colours_among_the_sets(void) {
	Settings s = settings_default();
	s.sets = 1u << 5;
	s.made_up = true;
	int made_up = 0;
	for (uint32_t seed = 0; seed < 200; seed++) {
		uint32_t used, again;
		Pattern p = settings_pick(&s, seed, &used);
		CHECK(p.set == 5 || p.set == SET_COUNT);
		CHECK(same(settings_pick(&s, used, &again), p));
		made_up += p.set == SET_COUNT;
	}
	CHECK(made_up > 60 && made_up < 140);
	s.sets = 0;
	uint32_t used;
	CHECK(settings_pick(&s, 1, &used).set == SET_COUNT);
}

int main(void) {
	puts_back_defaults();
	keeps_what_is_allowed();
	picks_as_linjal_by_default();
	picks_only_what_is_wanted();
	makes_up_colours_among_the_sets();
	CHECK_DONE();
}
