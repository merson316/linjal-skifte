#include "core/settings.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "core/link.h"

#define ALL_SETS ((1u << SET_COUNT) - 1)

/* Not the bytes between the fields: what's in those is up to the compiler. What only its own kind goes by is
 * compared as a link has it. */
static bool same(Pattern a, Pattern b) {
	static char one[LINK_ROOM], other[LINK_ROOM];
	__builtin_clear_padding(&a);
	__builtin_clear_padding(&b);
	return memcmp(&a, &b, offsetof(Pattern, dither)) == 0 && link_make(&a, 100, 1920, 1080, one) && link_make(&b, 100, 1920, 1080, other) &&
		strcmp(one, other) == 0;
}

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
	CHECK(s.kinds == ALL_KINDS && s.sets == (1u << SET_COUNT) - 1);
}

static void keeps_what_is_allowed(void) {
	Settings s = settings_default();
	s.wallpaper_minutes = 1440;
	s.saver_seconds = 300;
	s.kinds = 1u << K_WAVES;
	s.sets = 0;
	s.made_up = s.paused = true;
	s.look = (Look){50, 40, 0};
	s.fade_ms = 0;
	Settings before = s;
	settings_fix(&s);
	CHECK(s.wallpaper_minutes == before.wallpaper_minutes && s.saver_seconds == before.saver_seconds);
	CHECK(s.kinds == before.kinds && s.made_up && s.paused);
	CHECK(s.sets == 0); /* no sets is fine with colours made up */
	CHECK(s.look.size == 50 && s.look.brightness == 40 && s.look.strength == 0 && s.fade_ms == 0);
	s.made_up = false;
	s.own = true;
	settings_fix(&s);
	CHECK(s.sets == 0); /* nor with one's own */
	s.look = (Look){0, -3, 900};
	s.fade_ms = 12;
	s.own_colors[0][2] = 0xff123456;
	settings_fix(&s);
	CHECK(s.look.size == SIZE_LEAST && s.look.brightness == BRIGHTNESS_LEAST);
	CHECK(s.look.strength == STRENGTH_MOST && s.fade_ms == 1000 && s.own_colors[0][2] == 0x123456);
}

static void picks_as_linjal_by_default(void) {
	Settings s = settings_default();
	for (uint32_t seed = 0; seed < 500; seed++) {
		uint64_t used;
		CHECK(same(settings_pick(&s, seed, &used), pattern_random(seed)) && used == seed);
	}
}

static void picks_only_what_is_wanted(void) {
	Settings s = settings_default();
	s.kinds = 1u << K_RINGS;
	s.sets = 1u << 3;
	for (uint32_t seed = 0; seed < 200; seed++) {
		uint64_t used, again;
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
		uint64_t used, again;
		Pattern p = settings_pick(&s, seed, &used);
		CHECK(p.set == 5 || p.set == SET_MADE_UP);
		CHECK(same(settings_pick(&s, used, &again), p));
		made_up += p.set == SET_MADE_UP;
	}
	CHECK(made_up > 60 && made_up < 140);
	s.sets = 0;
	uint64_t used;
	CHECK(settings_pick(&s, 1, &used).set == SET_MADE_UP);
}

/* The colours that a kind has for itself, though sets are left out: as often as the others come, and not when trying a set. */
static void uses_a_kinds_own_colours(void) {
	Settings s = settings_default();
	s.sets = 1u << 5;
	for (int i = 0; i < 3; i++) {
		int own = 0, usual = 0;
		for (uint32_t seed = 0; seed < 600; seed++) {
			uint64_t used, again;
			s.its_own = false;
			Pattern p = settings_pick(&s, seed, &used);
			CHECK(p.set != SET_ITS_OWN);
			usual += p.kind == K_MAP || p.kind == K_CITY;
			s.its_own = true;
			Pattern q = settings_pick(&s, seed, &again);
			CHECK(again == used && q.kind == p.kind && (q.set == p.set || q.set == SET_ITS_OWN));
			CHECK(same(settings_pick(&s, used, &again), q) && again == used);
			CHECK(same(settings_pick(&s, seed_exact(used, q.set), &again), q));
			own += q.set == SET_ITS_OWN;
		}
		CHECK(own > 100 && own < 500 && usual < 60);
		if (i == 0) s.made_up = true;
		else s.sets = 0, s.accent = true, s.own = 2;
	}
	uint64_t used;
	CHECK(settings_try(&s, K_MAP, 3, 7, &used).set == 3);
	Settings other = s;
	CHECK(settings_look_alike(&s, &other));
	other.its_own = false;
	CHECK(!settings_look_alike(&s, &other) && !settings_default().its_own);
}

/* With no other colours chosen, kinds have their own, or else any of the sets. */
static void uses_only_kinds_own_colours(void) {
	Settings s = settings_default();
	s.sets = 0;
	CHECK(!settings_possible(&s));
	s.its_own = true;
	settings_fix(&s);
	CHECK(settings_possible(&s) && s.sets == 0);
	s.kinds = 1u << K_WAVES | (uint64_t)1 << K_MAP;
	uint64_t used, again;
	uint32_t sets = 0;
	int maps = 0;
	for (uint32_t seed = 0; seed < 600; seed++) {
		Pattern p = settings_pick(&s, seed, &used);
		CHECK(same(settings_pick(&s, used, &again), p) && again == used);
		if (p.kind == K_MAP) CHECK(p.set == SET_ITS_OWN), maps++;
		else sets |= 1u << p.set;
	}
	CHECK(maps > 200 && maps < 400 && (sets & ALL_SETS) == ALL_SETS);
	s.kinds = 0;
	CHECK(!settings_possible(&s));
}

/* Another is of the same kind in colours that are chosen, or in the same colours and of a kind that's chosen. */
static void finds_another(void) {
	Settings s = settings_default();
	s.kinds = 1u << K_RINGS | 1u << K_WAVES | 1u << K_FLOW;
	s.sets = 1u << 2 | 1u << 5;
	s.made_up = true;
	uint64_t used;
	int kinds[KIND_COUNT] = {0}, sets[SET_NUMBERS] = {0};
	for (uint32_t seed = 0; seed < 100; seed++) {
		Settings t = settings_for_another(&s, K_RINGS, 5, true);
		Pattern p = settings_pick(&t, seed, &used);
		CHECK(p.kind == K_RINGS);
		sets[p.set]++;
		t = settings_for_another(&s, K_RINGS, 7, false); /* in colours that are only tried */
		p = settings_pick(&t, seed, &used);
		CHECK(p.set == 7 && same(settings_pick(&s, seed_exact(used, p.set), &used), p));
		kinds[p.kind]++;
	}
	CHECK(sets[2] > 20 && sets[SET_MADE_UP] > 20 && sets[2] + sets[SET_MADE_UP] == 100);
	CHECK(kinds[K_WAVES] > 20 && kinds[K_FLOW] > 20 && kinds[K_WAVES] + kinds[K_FLOW] == 100);
	/* The same again if there's nothing else. */
	s.kinds = 1u << K_RINGS, s.sets = 1u << 5, s.made_up = false;
	Settings t = settings_for_another(&s, K_RINGS, 5, true);
	CHECK(t.kinds == s.kinds && t.sets == s.sets);
	t = settings_for_another(&s, K_RINGS, 5, false);
	CHECK(t.kinds == s.kinds && t.sets == s.sets);
	s.kinds = 0;
	CHECK(settings_for_another(&s, K_RINGS, 5, false).kinds == 1u << K_RINGS);
	/* A kind's own colours are no other kind's, and stay while no set is left out. */
	s = settings_default();
	t = settings_for_another(&s, K_MAP, SET_ITS_OWN, false);
	CHECK(t.sets == s.sets && t.kinds == (ALL_KINDS & ~((uint64_t)1 << K_MAP)));
	t = settings_for_another(&s, K_MAP, 3, true);
	CHECK(t.sets == s.sets && settings_pick(&t, 1, &used).set == SET_ITS_OWN);
}

static void uses_own_colours(void) {
	Settings s = settings_default();
	s.sets = 1u << 5;
	s.made_up = true, s.own = 1;
	s.own_colors[0][0] = 0x102030;
	int counts[3] = {0};
	for (uint32_t seed = 0; seed < 600; seed++) {
		uint64_t used, again;
		Pattern p = settings_pick(&s, seed, &used);
		CHECK(same(settings_pick(&s, used, &again), p) && again == used);
		counts[p.set == 5 ? 0 : p.set == SET_MADE_UP ? 1 : 2]++;
		if (p.set != SET_OWN) continue;
		CHECK(p.color_count == (p.kind == K_BOTANICAL ? 6 : 4)); /* plants need six, and mix them from the four */
		CHECK(p.colors[0].r == 0x10 && p.colors[0].g == 0x20 && p.colors[0].b == 0x30);
	}
	for (int i = 0; i < 3; i++) CHECK(counts[i] > 140 && counts[i] < 260);
}

static void uses_the_accent_colours(void) {
	Settings s = settings_default();
	CHECK(!s.accent && s.save_shape == SAVE_AS_MONITOR && s.lock_screen == LOCK_SAME);
	s.sets = 1u << 5;
	s.made_up = s.accent = true, s.own = 1;
	s.accent_colors[0] = 0x102030;
	s.accent_colors[3] = 0xa0b0c0;
	int count = 0;
	for (uint32_t seed = 0; seed < 600; seed++) {
		uint64_t used, again;
		Pattern p = settings_pick(&s, seed, &used);
		CHECK(same(settings_pick(&s, used, &again), p) && again == used);
		if (p.set != SET_ACCENT) continue;
		count++;
		if (p.kind == K_BOTANICAL) continue; /* which puts them where plants have them */
		CHECK(p.color_count == 4 && p.colors[0].g == 0x20);
		CHECK(p.colors[3].r == 0xa0 || p.kind == K_SCANLINES); /* which has an order of its own for them */
	}
	CHECK(count > 100 && count < 200);
	s.sets = 0;
	s.made_up = false, s.own = 0;
	settings_fix(&s);
	CHECK(s.sets == 0); /* it's enough by itself */
	uint64_t used;
	CHECK(settings_pick(&s, 1, &used).set == SET_ACCENT);
	Settings other = s;
	CHECK(settings_look_alike(&s, &other));
	other.accent_colors[1] ^= 1;
	CHECK(!settings_look_alike(&s, &other));
	s.accent = other.accent = false;
	CHECK(settings_look_alike(&s, &other)); /* they don't matter when they aren't used */
}

/* A seed from before there were more patterns is the picture it was. */
static void keeps_old_seeds(void) {
	Settings s = settings_default();
	uint64_t used;
	int retired = 0;
	for (uint32_t seed = 0; seed < 500; seed++) {
		Pattern p = settings_pick(&s, SEED_FIRST | seed, &used);
		CHECK(p.old && same(p, pattern_of(SEED_FIRST | seed)) && used == (SEED_FIRST | seed));
		retired += p.set == SET_RETIRED;
	}
	CHECK(retired > 10);
	/* Until it isn't what's wanted: then it's a new one. */
	s.sets = 1u << 3;
	s.kinds = 1u << K_RINGS | 1u << K_PENROSE;
	int kept = 0;
	for (uint32_t seed = 0; seed < 500; seed++) {
		Pattern p = settings_pick(&s, SEED_FIRST | seed, &used);
		CHECK(p.set == 3 && (p.kind == K_RINGS || p.kind == K_PENROSE) && p.old == (used >> 32 == SEED_FIRST >> 32));
		kept += p.old;
	}
	CHECK(kept > 0 && kept < 20);
	/* Own and made up colours were dealt over the twelve sets there were. */
	s = settings_default();
	s.made_up = true, s.own = 1;
	int counts[3] = {0};
	for (uint32_t seed = 0; seed < 4000; seed++) {
		Pattern p = settings_pick(&s, SEED_FIRST | seed, &used);
		if (p.old) counts[p.set == SET_OWN ? 0 : p.set == SET_MADE_UP ? 1 : 2]++;
	}
	CHECK(counts[0] > 10 && counts[1] > 10 && counts[2] > 10 * counts[0] / 2);
}

/* And one from 1.0: its Chevrons are Classic, and all its colours take as much. */
static void keeps_v1_seeds(void) {
	Settings s = settings_default();
	uint64_t used;
	int chevrons = 0, changed = 0;
	for (uint32_t seed = 0; seed < 2000; seed++) {
		Pattern p = settings_pick(&s, SEED_V1 | seed, &used), now = pattern_of(seed);
		CHECK(same(p, pattern_random_v1(seed, NULL)) && used == (SEED_V1 | seed));
		CHECK(!p.old && !p.share_count && (p.kind != K_CHEVRONS || p.variant == V_CLASSIC));
		CHECK(now.kind != K_CHEVRONS || now.variant != V_CLASSIC);
		chevrons += p.kind == K_CHEVRONS;
		changed += now.share_count > 0;
	}
	CHECK(chevrons > 10 && changed > 400 && changed < 600);
}

/* Colours from elsewhere take the shares that were thrown: one for each of the four. */
static void shares_own_colours(void) {
	Settings s = settings_default();
	s.sets = 0;
	s.own = true;
	uint64_t used;
	int shared = 0;
	for (uint32_t seed = 0; seed < 300; seed++) {
		Pattern p = settings_pick(&s, seed, &used);
		if (p.kind == K_BOTANICAL) continue; /* which has six, and no shares */
		CHECK(p.color_count == 4 && (p.share_count == 0 || p.share_count == 4));
		double whole = 0;
		for (int i = 0; i < 4; i++) {
			CHECK(pattern_share(&p, i) > 0);
			whole += pattern_share(&p, i);
		}
		CHECK(whole > 0.999999 && whole < 1.000001);
		shared += p.share_count > 0;
	}
	CHECK(shared > 40 && shared < 110);
}

/* How often one in a row of them is of the same kind, or has the same colours, as one of those
 * just before it. */
typedef struct {
	int kinds, sets, families[FAMILY_COUNT];
} Repeats;

static Repeats repeats_in(const Settings *s, int length, int back) {
	Repeats found = {0};
	Recent recent = {0};
	Pattern before[RECENT_COUNT] = {0};
	for (int i = 0; i < length; i++) {
		uint64_t used, again;
		Pattern p = settings_pick_unlike(s, (uint32_t)i * 2654435761u, recent.seeds, recent.count, &used);
		CHECK(same(p, settings_pick(s, used, &again)) && again == used); /* to be drawn again */
		bool kind = false, set = false;
		for (int k = 0; k < back && k < recent.count; k++) {
			kind |= before[k].kind == p.kind;
			set |= before[k].set == p.set;
		}
		found.kinds += kind;
		found.sets += set;
		found.families[KINDS[p.kind].family]++;
		recent_add(&recent, used);
		CHECK(recent.seeds[0] == used && recent.count == (i < RECENT_COUNT ? i + 1 : RECENT_COUNT));
		memmove(&before[1], before, sizeof before - sizeof *before);
		before[0] = p;
	}
	return found;
}

static void picks_unlike_the_last(void) {
	Settings s = settings_default();
	Repeats r = repeats_in(&s, 4000, RECENT_COUNT);
	CHECK(r.kinds == 0 && r.sets == 0);
	for (int i = 0; i < FAMILY_COUNT; i++) CHECK(r.families[i] > 700 && r.families[i] < 1450); /* the largest a little more often */
	/* Own and made up colours are sets like others. */
	s.sets = 1 | 1u << 4;
	s.made_up = true, s.own = 1;
	r = repeats_in(&s, 500, RECENT_COUNT);
	CHECK(r.kinds == 0 && r.sets < 10); /* one of the four is left each time: it isn't always found */
	/* With less to choose from it's at least not the same twice in a row. */
	s = settings_default();
	s.kinds = 1u << K_RINGS | 1u << K_PENROSE;
	s.sets = 1u << 3 | 1u << 5;
	r = repeats_in(&s, 200, 1);
	CHECK(r.kinds == 0 && r.sets < 10);
	/* With one kind its colours differ, and with nothing to choose there's still a picture. */
	s.kinds = 1u << K_FLOW;
	r = repeats_in(&s, 200, 1);
	CHECK(r.kinds == 199 && r.sets == 0);
	s.sets = 1u << 3;
	r = repeats_in(&s, 50, 1);
	CHECK(r.kinds == 49 && r.sets == 49);
}

static void picks_what_is_asked(void) {
	Settings s = settings_default();
	s.made_up = s.accent = true, s.own = 1;
	for (int i = 0; i < KIND_COUNT * 2; i++) { /* each kind, and each set, twice */
			int kind = i % KIND_COUNT, set = i % (SET_COUNT + 3);
			uint64_t used, again;
			/* These only have colours of their own while no set is left out. */
			if ((kind == K_PIXEL_LAND || kind == K_SCANLINES || kind == K_BOTANICAL || kind == K_MAP) && set < SET_COUNT) set = SET_MADE_UP;
			Pattern p = settings_pick_like(&s, kind, set, (uint32_t)(kind * 977 + set), &used);
			CHECK((int)p.kind == kind && p.set == set);
			CHECK(same(p, settings_pick(&s, used, &again)) && again == used); /* the preview's seed */
		}
	uint64_t used;
	CHECK(settings_pick_like(&s, K_FLOW, -1, 5, &used).kind == K_FLOW);
	CHECK(settings_pick_like(&s, -1, 3, 5, &used).set == 3);
	/* A set that isn't wanted can't be had: the kind still is. */
	s.sets = 1;
	s.made_up = s.accent = false, s.own = 0;
	Pattern p = settings_pick_like(&s, K_RINGS, 4, 5, &used);
	CHECK(p.kind == K_RINGS && p.set == 0);
}

/* Nu Industrial has colours of its own, for as long as no set is left out. */
static void keeps_a_kinds_own_colors(void) {
	Settings s = settings_default(), some = s;
	s.kinds = some.kinds = 1u << K_INDUSTRIAL;
	some.sets = 1u << 3 | 1u << 5;
	int own = 0;
	for (uint32_t i = 0; i < 200; i++) {
		uint64_t used, again;
		Pattern p = settings_pick(&s, i * 7919, &used);
		own += p.set == SET_ITS_OWN;
		CHECK(same(p, pattern_of(used)));
		uint64_t exact = seed_exact(used, p.set);
		CHECK(same(p, settings_pick(&some, exact, &again)) && again == exact); /* a kept one stays, whatever is chosen */
		p = settings_pick(&some, i * 7919, &used);
		CHECK(p.kind == K_INDUSTRIAL && (p.set == 3 || p.set == 5));
	}
	CHECK(own > 100 && own < 200);
}

static void tries_what_is_not_chosen(void) {
	Settings s = settings_default();
	s.kinds = 1u << K_TRIANGLES;
	s.sets = 1u << 0;
	s.made_up = s.accent = false, s.own = 0;
	for (int i = 0; i < KIND_COUNT; i++) {
		int set = i % (SET_COUNT + 3);
		uint64_t used, again;
		Pattern p = settings_try(&s, i, set, (uint32_t)(i * 131 + 7), &used);
		CHECK((int)p.kind == i && p.set == set && seed_set_of(used) == set);
		CHECK(same(p, settings_pick(&s, used, &again)) && again == used);
	}
	/* New ones each time. */
	uint64_t one, two;
	settings_try(&s, K_PENROSE, 2, 1, &one);
	settings_try(&s, K_PENROSE, 2, 2, &two);
	CHECK(one != two);
	/* Colours that seeds can't give: the kind with what's chosen. */
	Pattern p = settings_try(&s, K_FLOW, SET_LINK, 3, &one);
	CHECK(p.kind == K_FLOW && p.set == 0 && seed_set_of(one) == 0);
}

static void keeps_exact_seeds(void) {
	Settings s = settings_default();
	s.made_up = true, s.own = 1;
	for (uint32_t i = 0; i < 300; i++) {
		uint64_t used, again;
		Pattern p = settings_pick(&s, i, &used);
		uint64_t exact = seed_exact(used, p.set);
		CHECK(seed_set_of(exact) == p.set && seed_set_of(used) == -1);
		/* The same whatever is chosen now. */
		Settings other = s;
		other.kinds = 1u << (p.kind == K_FLOW ? K_RINGS : K_FLOW);
		other.sets = 1u << (p.set == 2 ? 3 : 2);
		other.made_up = false;
		Pattern q = settings_pick(&other, exact, &again);
		CHECK(again == exact && q.kind == p.kind && q.set == p.set && q.color_count == p.color_count);
		CHECK(memcmp(q.colors, p.colors, sizeof p.colors) == 0);
		/* And in files. */
		CHECK(seed_kept(seed_kept(exact)) == exact && seed_set_of(seed_kept(exact)) == p.set);
		uint64_t old = seed_exact(SEED_V1 | i, 0);
		CHECK(seed_kept(seed_kept(old)) == old && seed_set_of(old) == 0);
	}
	/* Its own colours are as they are now. */
	Settings mine = s;
	mine.own_colors[0][0] = 0x123456;
	uint64_t used;
	CHECK(settings_pick(&mine, seed_exact(5, SET_OWN), &used).colors[0].g == 0x34);
	/* Those that seeds can't give aren't kept. */
	CHECK(seed_set_of(seed_exact(5, SET_LINK)) == -1 && seed_set_of(seed_exact(5, -1)) == -1);
}

static Look at(Look look, bool night_dims, int minute) {
	Settings s = settings_default();
	s.look = look;
	s.night_dims = night_dims;
	return look_at(&s, minute);
}

static void dims_at_night(void) {
	Settings s = settings_default();
	Look look = {100, 100, 100};
	CHECK(at(look, false, 23 * 60).brightness == 100);
	CHECK(at(look, true, 12 * 60).brightness == 100);
	CHECK(at(look, true, (20 * 60)).brightness == 60 && at(look, true, 0).brightness == 60);
	CHECK(at(look, true, (7 * 60) - 1).brightness == 60 && at(look, true, (7 * 60)).brightness == 100);
	look.brightness = 50;
	CHECK(at(look, true, 0).brightness == look.brightness * 60 / 100 && at(look, true, 0).size == 100);
	/* When it changes next, in minutes. */
	CHECK(night_at(&s, 0) && night_at(&s, 20 * 60) && !night_at(&s, 7 * 60) && !night_at(&s, 12 * 60));
	CHECK(night_change_in(&s, 12 * 60) == 8 * 60 && night_change_in(&s, 20 * 60) == 11 * 60);
	CHECK(night_change_in(&s, 0) == 7 * 60 && night_change_in(&s, 7 * 60) == 13 * 60);
	/* As the user has set it: over midnight or not, or never. */
	s.night_from = 30;
	s.night_to = 5 * 60 + 30;
	CHECK(!night_at(&s, 0) && night_at(&s, 30) && !night_at(&s, 5 * 60 + 30) && !night_at(&s, 23 * 60));
	CHECK(night_change_in(&s, 23 * 60) == 90 && night_change_in(&s, 30) == 5 * 60);
	s.night_to = 30;
	CHECK(!night_at(&s, 30) && !night_at(&s, 12 * 60) && night_change_in(&s, 12 * 60) > 0);
	s.night_from = 1440;
	s.night_to = -1;
	settings_fix(&s);
	CHECK(s.night_from == 20 * 60 && s.night_to == 7 * 60);
}

static void takes_over_old_choices(void) {
	uint64_t kinds = 0x7fff;
	uint32_t sets = 0xfff;
	settings_from_old(&kinds, &sets);
	CHECK(kinds == ALL_KINDS && sets == (1u << SET_COUNT) - 1); /* all stays all */
	kinds = 1u << K_RINGS | 1;
	sets = 1 | 1u << 1 | 1u << 2 | 1u << 11; /* Dusk, Woodland, Deep sea, Plum */
	settings_from_old(&kinds, &sets);
	CHECK(kinds == (1u << K_RINGS | 1) && sets == (1 | 1u << 1 | 1u << 10));
	kinds = sets = 0;
	settings_from_old(&kinds, &sets);
	CHECK(!kinds && !sets);
	/* All the 29 of Skifte 1.3 takes in what's new, and fewer doesn't. */
	CHECK(settings_more_kinds((1u << V13_KIND_COUNT) - 1, V13_KIND_COUNT) == ALL_KINDS);
	CHECK(settings_more_kinds((1u << V15_KIND_COUNT) - 1, V15_KIND_COUNT) == ALL_KINDS);
	CHECK(settings_more_kinds(((uint64_t)1 << V16_KIND_COUNT) - 1, V16_KIND_COUNT) == ALL_KINDS);
	CHECK(settings_more_kinds(((uint64_t)1 << V17_KIND_COUNT) - 1, V17_KIND_COUNT) == ALL_KINDS);
	CHECK(settings_more_kinds(((uint64_t)1 << V18_KIND_COUNT) - 1, V18_KIND_COUNT) == ALL_KINDS);
	CHECK(settings_more_kinds(((uint64_t)1 << V20_KIND_COUNT) - 1, V20_KIND_COUNT) == ALL_KINDS);
	CHECK(settings_more_kinds(1u << K_RINGS | 1, V13_KIND_COUNT) == (1u << K_RINGS | 1));
	CHECK(settings_more_kinds((1u << V13_KIND_COUNT) - 1, KIND_COUNT) == (1u << V13_KIND_COUNT) - 1); /* turned off since */
}

/* Which kind and colours seeds of each version give when there are others than the sets: as they have
 * since 1.0, or wallpapers in use would change. */
static void gives_seeds_their_colors(void) {
	Settings s = settings_default();
	s.made_up = s.accent = true, s.own = 1;
	s.sets = 1u << 3 | 1u << 9 | 1;
	static const struct {
		uint64_t seed;
		int kind, set;
	} wanted[] = {
		{SEED_V15 | 11749833u, 20, 19}, {SEED_V15 | 720151243u, 27, 0}, {SEED_V15 | 1885888168u, 29, 19}, {SEED_V15 | 4284340230u, 18, 18}, {SEED_V15 | 917466229u,
		14, 0}, {SEED_V15 | 2479667446u, 8, 3}, {SEED_V1 | 47515u, 28, 17}, {SEED_V15 | 2659834277u, 2, 3}, {SEED_V15 | 1667267958u, 22, 9},
		{SEED_V15 | 3978463199u, 24, 18}, {SEED_V15 | 2744713929u, 26, 18}, {SEED_V15 | 641288677u, 20, 18}, {SEED_V15 | 1617762421u, 24, 17},
		{SEED_V15 | 1500094695u, 29, 0}, {SEED_V15 | 1803409197u, 12, 0}, {SEED_V15 | 2553462153u, 4, 17}, {SEED_V15 | 1886439915u, 8, 3}, {SEED_V15 | 109175483u,
		20, 17}, {SEED_V15 | 210036890u, 26, 0}, {SEED_V15 | 798012123u, 22, 19}, {SEED_V15 | 158381u, 30, 18}, {SEED_V15 | 3324611081u, 27, 9},
		{SEED_V15 | 2353202381u, 29, 19}, {SEED_FIRST | 182138u, 11, 3}};
	for (size_t i = 0; i < sizeof wanted / sizeof *wanted; i++) {
		uint64_t used;
		Pattern p = settings_pick(&s, wanted[i].seed, &used);
		CHECK(used == wanted[i].seed && (int)p.kind == wanted[i].kind && p.set == wanted[i].set);
	}
}

static void reads_seeds_as_kept(void) {
	/* A bare number in a file is from before. */
	/* A link's stands for its file, whichever version kept it: 1.3 wrote a 2 there. */
	CHECK(seed_kept(seed_link(5) | (uint64_t)2 << 32) == seed_link(5) && seed_kept(seed_kept(seed_link(5))) == seed_link(5));
	/* One that's kept exact is the same as the throw it came from. */
	CHECK(seeds_alike(seed_exact(77, 3), 77) && seeds_alike(77, seed_exact(77, 3)) && !seeds_alike(seed_exact(77, 3), seed_exact(77, 4)));
	CHECK(!seeds_alike(seed_link(77), 77) && !seeds_alike(78, 77) && seeds_alike(seed_link(7), seed_link(7)));
	const uint64_t marked_by_v1 = (uint64_t)1 << 32, marked_by_v14 = (uint64_t)3 << 32, marked_by_v15 = (uint64_t)4 << 32, marked_by_v16 = (uint64_t)5 << 32, marked_by_v17 = (uint64_t)6 << 32, marked_by_v18 = (uint64_t)7 << 32, marked_by_v20 = (uint64_t)8 << 32;
	CHECK(seed_kept(marked_by_v20 | 77) == (SEED_V20 | 77) && seed_kept(SEED_V20 | 77) == (marked_by_v20 | 77));
	CHECK(seed_kept(marked_by_v18 | 77) == (SEED_V18 | 77) && seed_kept(SEED_V18 | 77) == (marked_by_v18 | 77));
	CHECK(seed_kept(marked_by_v17 | 77) == (SEED_V17 | 77) && seed_kept(SEED_V17 | 77) == (marked_by_v17 | 77));
	CHECK(seed_kept(marked_by_v16 | 77) == (SEED_V16 | 77) && seed_kept(SEED_V16 | 77) == (marked_by_v16 | 77));
	CHECK(seed_kept(marked_by_v15 | 77) == (SEED_V15 | 77) && seed_kept(SEED_V15 | 77) == (marked_by_v15 | 77));
	CHECK(seed_kept(marked_by_v14 | 77) == (SEED_V14 | 77) && seed_kept(SEED_V14 | 77) == (marked_by_v14 | 77));
	CHECK(seed_kept(77 | (uint64_t)2 << 32) == (SEED_V13 | 77));
	CHECK(seed_kept(77) == (SEED_FIRST | 77) && seed_kept(SEED_FIRST | 77) == 77);
	CHECK(seed_kept(marked_by_v1 | 77) == (SEED_V1 | 77) && seed_kept(SEED_V1 | 77) == (marked_by_v1 | 77));
	CHECK(seed_kept(seed_kept(4294967295u)) == 4294967295u);
	/* And one from a later version, should this one be put back, is at least a seed. */
	CHECK(seed_kept((uint64_t)9 << 32 | 77) == 77);
}

static void changes_colours(void) {
	Pattern p = pattern_random(3);
	Pattern grey = p, dim = p;
	look_colors(&grey, &(Look){100, 100, 100});
	CHECK(same(grey, p));
	look_colors(&grey, &(Look){100, 100, 0});
	for (int i = 0; i < p.color_count; i++)
		CHECK(grey.colors[i].r == grey.colors[i].g && grey.colors[i].g == grey.colors[i].b);
	look_colors(&dim, &(Look){100, 50, 100});
	for (int i = 0; i < p.color_count; i++) {
		CHECK(abs(dim.colors[i].r * 2 - p.colors[i].r) <= 1 && dim.colors[i].a == p.colors[i].a);
		CHECK(abs(dim.colors[i].b * 2 - p.colors[i].b) <= 1);
	}
	Settings a = settings_default(), b = a;
	b.wallpaper_minutes = 5;
	b.own_colors[0][0] = 1;
	CHECK(settings_look_alike(&a, &b));
	b.look.size = 150;
	CHECK(!settings_look_alike(&a, &b));
	b = a;
	b.kinds = 1;
	CHECK(!settings_look_alike(&a, &b));
	b = a;
	b.span = true;
	CHECK(!settings_look_alike(&a, &b));
	b = a;
	b.night_dims = !a.night_dims;
	CHECK(!settings_look_alike(&a, &b));
	b = a;
	b.hotkey = HOTKEY_N;
	b.favourites = FAVOURITES_ONLY;
	CHECK(settings_look_alike(&a, &b));
}

static void fixes_the_new_choices(void) {
	Settings s = settings_default();
	CHECK(s.updates && s.hotkey == HOTKEY_S && !s.span && !s.night_dims && s.favourites == FAVOURITES_SOMETIMES);
	s.favourites = 9;
	s.span = true;
	settings_fix(&s);
	CHECK(s.favourites == FAVOURITES_SOMETIMES && s.span && s.one_for_all);
	/* A link's pattern is kept apart: its number, and nothing for the settings. */
	uint64_t link = seed_link(7);
	CHECK(seed_is_link(link) && (uint32_t)link == 7 && seed_set_of(link) == -1 && !seed_is_link(7));
	CHECK(seed_kept(seed_kept(link)) == link && seed_is_link(seed_kept(link)));
	CHECK(!seed_is_link(seed_exact(7, SET_OWN)));
}

static void has_several_own_colours(void) {
	Settings s = settings_default();
	CHECK(!s.own && settings_sets(&s) == SET_COUNT && s.own_colors[0][0] == 0x10243d);
	s.sets = 0;
	s.own = 1u << 2 | 1u << 3 | 1u << 9;
	settings_fix(&s);
	CHECK(s.own == (1u << 2 | 1u << 3) && s.sets == 0 && settings_sets(&s) == 2);
	s.own_colors[2][0] = 0x102030;
	s.own_colors[3][0] = 0x405060;
	int counts[2] = {0};
	for (uint32_t seed = 0; seed < 200; seed++) {
		uint64_t used, again;
		Pattern p = settings_pick(&s, seed, &used);
		int place = own_of_set(p.set);
		CHECK(place == 2 || place == 3);
		CHECK(p.colors[0].r == (place == 2 ? 0x10 : 0x40));
		counts[place - 2]++;
		/* Kept exact it has the same colours whatever is chosen, in files too. */
		uint64_t exact = seed_kept(seed_kept(seed_exact(used, p.set)));
		Settings other = settings_default();
		memcpy(other.own_colors, s.own_colors, sizeof s.own_colors);
		CHECK(seed_set_of(exact) == p.set && same(settings_pick(&other, exact, &again), p) && again == exact);
	}
	CHECK(counts[0] > 60 && counts[1] > 60);
	for (int i = 0; i < OWN_COUNT; i++) {
		int set = set_of_own(i);
		CHECK(own_of_set(set) == i && set_is_offered(set) && settings_colors(&s, set) == s.own_colors[i]);
		uint64_t used;
		CHECK(settings_try(&s, K_RINGS, set, 9, &used).set == set && seed_set_of(used) == set);
		settings_use(&s, set, true);
		CHECK(settings_uses(&s, set));
		settings_use(&s, set, false);
		CHECK(!settings_uses(&s, set));
	}
	CHECK(own_of_set(SET_ACCENT) == -1 && own_of_set(SET_LINK) == -1 && !set_is_offered(SET_LINK) && !set_is_offered(SET_RETIRED));
	CHECK(settings_colors(&s, 3) == NULL && settings_colors(&s, SET_ACCENT) == s.accent_colors);
	CHECK(!strcmp(colors_name(set_of_own(3)), "Your colours 4"));
	/* The others don't change what the first gives, nor what a seed from before gives. */
	Settings a = settings_default(), b = a;
	a.own = 1;
	b.own = 1;
	b.own_colors[1][0] ^= 1;
	CHECK(settings_look_alike(&a, &b));
	b.own_colors[0][0] ^= 1;
	CHECK(!settings_look_alike(&a, &b));
}

static void fixes_the_choices_of_1_5(void) {
	Settings s = settings_default();
	CHECK(s.lock_screen == LOCK_SAME && s.battery_waits == BATTERY_NEVER && s.tone == TONE_OFF && !s.all_desktops && !s.saver_span);
	s.battery_waits = 7;
	s.lock_screen = -1;
	s.save_shape = 9;
	s.tone = TONE_CHOICES;
	settings_fix(&s);
	CHECK(s.tone == TONE_OFF);
	CHECK(s.lock_screen == LOCK_SAME && s.battery_waits == BATTERY_NEVER && s.save_shape == SAVE_AS_MONITOR);
	/* What was on in 1.4 means what it did. */
	CHECK(BATTERY_ALWAYS == 1 && LOCK_ITS_OWN == 1);
}

int main(void) {
	has_several_own_colours();
	fixes_the_choices_of_1_5();
	puts_back_defaults();
	keeps_what_is_allowed();
	picks_as_linjal_by_default();
	picks_only_what_is_wanted();
	makes_up_colours_among_the_sets();
	uses_only_kinds_own_colours();
	finds_another();
	uses_own_colours();
	uses_a_kinds_own_colours();
	uses_the_accent_colours();
	keeps_old_seeds();
	keeps_v1_seeds();
	shares_own_colours();
	picks_unlike_the_last();
	picks_what_is_asked();
	keeps_a_kinds_own_colors();
	tries_what_is_not_chosen();
	keeps_exact_seeds();
	fixes_the_new_choices();
	dims_at_night();
	takes_over_old_choices();
	gives_seeds_their_colors();
	reads_seeds_as_kept();
	changes_colours();
	CHECK_DONE();
}
