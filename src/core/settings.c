#include "settings.h"

#include <string.h>

#include "color.h"
#include "kinds.h"
#include "num.h"

const int MINUTES[MINUTES_COUNT] = {1, 5, 15, 30, 60, 240, 720, 1440};
const int SECONDS[SECONDS_COUNT] = {10, 30, 60, 300};
const int FADES[FADES_COUNT] = {0, 1000, 3000};
const int FAVOURITES_PERCENT[FAVOURITES_CHOICES] = {0, 5, 50, 100};

/* A bit for each of so many: at least one, and at most 64. */
#define ALL(count) (((uint64_t)2 << ((count) - 1)) - 1)

Settings settings_default(void) {
	return (Settings){.wallpaper_minutes = 60, .saver_seconds = 30, .kinds = ALL(KIND_COUNT),
		.sets = ALL(SET_COUNT), .own_colors = {{0x10243d, 0x2a6f97, 0x61b8c4, 0xf2e3c6},
			{0x2b1a33, 0x8c3b6e, 0xe07a5f, 0xf4d9a6}, {0xf3efe6, 0x7d9d8c, 0xd98e5f, 0x2f4550},
			{0x14181f, 0x47536b, 0x93a3b8, 0xe6ebf2}},
		.accent_colors = {0x001a68, 0x0078d4, 0x4cc2ff, 0x99ebff},
		.look = {100, 100, 100}, .fade_ms = 1000, .hotkey = HOTKEY_S, .night_from = 20 * 60, .night_to = 7 * 60, .updates = true,
		.lock_screen = LOCK_SAME,
		.favourites = FAVOURITES_SOMETIMES};
}

static bool among(const int *list, int count, int value) {
	for (int i = 0; i < count; i++)
		if (list[i] == value) return true;
	return false;
}

static void hold(int *value, int least, int most) {
	if (*value < least) *value = least;
	if (*value > most) *value = most;
}

bool settings_wants_dark(const Settings *s, bool windows_is_dark) {
	return s->tone == TONE_DARK || (s->tone == TONE_MATCH && windows_is_dark);
}

bool settings_has_colors(const Settings *s) { return s->sets || s->made_up || s->own || s->accent; }

bool settings_possible(const Settings *s) { return s->kinds && (settings_has_colors(s) || s->its_own); }

void settings_fix(Settings *s) {
	Settings usual = settings_default();
	if (!among(MINUTES, MINUTES_COUNT, s->wallpaper_minutes))
		s->wallpaper_minutes = usual.wallpaper_minutes;
	if (!among(SECONDS, SECONDS_COUNT, s->saver_seconds)) s->saver_seconds = usual.saver_seconds;
	s->kinds &= usual.kinds;
	s->sets &= usual.sets;
	if (!s->kinds) s->kinds = usual.kinds;
	s->own &= ALL_OWN;
	if (!settings_possible(s)) s->sets = usual.sets;
	for (int i = 0; i < 4; i++) {
		for (int k = 0; k < OWN_COUNT; k++) s->own_colors[k][i] &= 0xffffff;
		s->accent_colors[i] &= 0xffffff;
	}
	if (s->battery_waits < 0 || s->battery_waits >= BATTERY_CHOICES) s->battery_waits = usual.battery_waits;
	if (s->lock_screen < 0 || s->lock_screen >= LOCK_CHOICES) s->lock_screen = usual.lock_screen;
	if (s->tone < 0 || s->tone >= TONE_CHOICES) s->tone = TONE_OFF;
	hold(&s->look.size, SIZE_LEAST, SIZE_MOST);
	hold(&s->look.brightness, BRIGHTNESS_LEAST, BRIGHTNESS_MOST);
	hold(&s->look.strength, STRENGTH_LEAST, STRENGTH_MOST);
	if (s->save_shape < 0 || s->save_shape >= SAVE_SHAPES_COUNT) s->save_shape = SAVE_AS_MONITOR;
	if (!among(FADES, FADES_COUNT, s->fade_ms)) s->fade_ms = usual.fade_ms;
	if (s->favourites < 0 || s->favourites >= FAVOURITES_CHOICES) s->favourites = usual.favourites;
	if (s->span) s->one_for_all = true;
	if (s->hotkey < 0 || s->hotkey >= HOTKEY_CHOICES) s->hotkey = usual.hotkey;
	if (s->night_from < 0 || s->night_from >= 24 * 60) s->night_from = usual.night_from;
	if (s->night_to < 0 || s->night_to >= 24 * 60) s->night_to = usual.night_to;
}

void settings_from_old(uint64_t *kinds, uint32_t *sets) {
	*kinds = *kinds == ALL(OLD_KIND_COUNT) ? ALL(KIND_COUNT) : *kinds & ALL(OLD_KIND_COUNT);
	/* Woodland, the second, has gone. */
	if (*sets == ALL(OLD_SET_COUNT)) *sets = ALL(SET_COUNT);
	else *sets = (*sets & 1) | (*sets & ALL(OLD_SET_COUNT)) >> 2 << 1;
}

uint64_t settings_more_kinds(uint64_t kinds, int known) {
	if (known < 1 || known >= KIND_COUNT) return kinds;
	return (kinds & ALL(known)) == ALL(known) ? ALL(KIND_COUNT) : kinds & ALL(known);
}

/* Whether a set is wanted, by its number. The one that has gone is while nothing's left out. */
static bool wants_set(const Settings *s, int set) {
	return set == SET_RETIRED ? s->sets == ALL(SET_COUNT) : s->sets >> set & 1;
}

/* Which colours a seed gives when there are others than the sets: a set's number, SET_MADE_UP,
 * SET_OWN and so on. An old one has the sets there were, and none that came later. */
static int colors_of(const Settings *s, uint64_t seed) {
	static const int OLD_SETS[OLD_SET_COUNT] = {0, SET_RETIRED, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
	bool old = seed >= SEED_FIRST;
	Rng rng = rng_make((double)(uint32_t)seed * 7001 + 3);
	int wanted = 0, choices[SET_NUMBERS];
	for (int i = 0; i < (old ? OLD_SET_COUNT : SET_COUNT); i++) {
		int set = old ? OLD_SETS[i] : i;
		if (wants_set(s, set)) choices[wanted++] = set;
	}
	if (s->made_up) choices[wanted++] = SET_MADE_UP;
	if (s->own & 1) choices[wanted++] = SET_OWN;
	if (s->accent && !old) choices[wanted++] = SET_ACCENT;
	for (int i = 1; i < OWN_COUNT && !old; i++)
		if (s->own >> i & 1) choices[wanted++] = set_of_own(i);
	return wanted ? choices[(int)(rng_next(&rng) * wanted)] : -1;
}

static Rgba of_number(uint32_t rgb) {
	return (Rgba){(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255};
}

static void give_colors(const Settings *s, uint64_t seed, Pattern *p, int choice);

/* The pattern of a seed, if it's one that's wanted. */
static bool fits(const Settings *s, uint64_t seed, Pattern *p) {
	if (!(s->kinds >> pattern_kind_of(seed) & 1)) return false;
	*p = pattern_of(seed);
	/* A kind's own colours stand in for a set's while no set is left out, or for any if that's wanted. What's chosen is still
	 * looked at, so that these kinds come no more often than others. */
	Pattern own = *p;
	if (!settings_has_colors(s)) return true; /* in its own, or else the set it came with */
	if (own.set == SET_ITS_OWN) *p = pattern_in_set(seed);
	bool others = s->made_up || s->own || s->accent;
	int choice = others ? colors_of(s, seed) : p->set;
	bool from_set = choice < SET_COUNT || choice == SET_RETIRED;
	if (choice < 0 || (from_set && !wants_set(s, p->set))) return false;
	/* A seed comes with one of the sets. Holding the other colours to one of them too gives them
	 * the same chance as each set that's wanted. */
	if (others && p->set != (from_set ? choice : 0)) return false;
	if (own.set == SET_ITS_OWN && (s->its_own || (from_set && s->sets == ALL(SET_COUNT)))) *p = own;
	else if (!from_set) give_colors(s, seed, p, choice);
	return true;
}

/* Colours other than the seed's set. */
static void give_colors(const Settings *s, uint64_t seed, Pattern *p, int choice) {
	p->set = choice;
	p->color_count = 4;
	if (p->share_count) {
		for (int i = p->share_count; i < 4; i++) p->shares[i] = 1;
		p->share_count = 4;
	}
	memset(p->colors, 0, sizeof p->colors);
	if (choice == SET_MADE_UP) pattern_made_up_colors((uint32_t)seed, p->colors);
	else
		for (int i = 0, k = own_of_set(choice); i < 4; i++)
			p->colors[i] = of_number((k >= 0 ? s->own_colors[k] : s->accent_colors)[i]);
	if (p->kind == K_SCANLINES) scanlines_take_colors(p);
	if (p->kind == K_BOTANICAL) botanical_wear(p);
	/* Light can't shine on paper. */
	if (p->kind == K_HEATMAP && color_lightness(p->colors[0]) > 0.62) p->heat.glow_strength = 0;
}

Pattern settings_pick(const Settings *settings, uint64_t seed, uint64_t *used) {
	Settings s = *settings;
	settings_fix(&s);
	Pattern p;
	int set = seed_set_of(seed);
	if (set >= 0) {
		p = set == SET_ITS_OWN ? pattern_of(seed) : pattern_in_set(seed);
		if (set >= SET_COUNT && set != SET_RETIRED && set != SET_ITS_OWN) give_colors(&s, seed, &p, set);
		*used = seed;
		return p;
	}
	Rng rng = rng_make((uint32_t)seed);
	while (!fits(&s, seed, &p)) seed = (uint32_t)(rng_next(&rng) * 4294967296.0);
	*used = seed;
	return p;
}

void recent_add(Recent *recent, uint64_t seed) {
	memmove(&recent->seeds[1], recent->seeds, sizeof recent->seeds - sizeof *recent->seeds);
	recent->seeds[0] = seed;
	if (recent->count < RECENT_COUNT) recent->count++;
}

#define TRIES 30
#define OTHERS_MOST 20

Pattern settings_pick_unlike(const Settings *s, uint64_t seed, const uint64_t *others, int count,
	uint64_t *used) {
	/* Not the patterns themselves: so many are more than Windows has a stack for. */
	struct { int kind, set; } other[OTHERS_MOST];
	Pattern best = {0};
	if (count > OTHERS_MOST) count = OTHERS_MOST;
	uint64_t unused;
	for (int i = 0; i < count; i++) {
		best = settings_pick(s, others[i], &unused);
		other[i].kind = (int)best.kind;
		other[i].set = best.set;
	}
	Rng rng = rng_make((double)(uint32_t)seed * 31 + 11);
	int least = -1;
	for (int i = 0; i < TRIES && least != 0; i++) {
		uint64_t tried;
		Pattern p = settings_pick(s, seed, &tried);
		int alike = 0;
		/* The kind shows more than the colours do. */
		for (int k = 0; k < count; k++)
			alike += (count - k) * (2 * ((int)p.kind == other[k].kind) + (p.set == other[k].set));
		if (least < 0 || alike < least) {
			least = alike;
			best = p;
			*used = tried;
		}
		seed = (uint32_t)(rng_next(&rng) * 4294967296.0);
	}
	return best;
}

#define LIKE_TRIES 4000000 /* about one in 1,500 fits both, at worst */

Pattern settings_pick_like(const Settings *settings, int kind, int set, uint64_t seed, uint64_t *used) {
	Settings s = *settings;
	settings_fix(&s);
	Rng rng = rng_make((double)(uint32_t)seed * 13 + 5);
	seed = (uint32_t)seed;
	for (int i = 0; i < LIKE_TRIES && (kind >= 0 || set >= 0); i++) {
		Pattern p;
		if ((kind < 0 || (int)pattern_kind_of(seed) == kind) && fits(&s, seed, &p) && (set < 0 || p.set == set)) {
			*used = seed;
			return p;
		}
		seed = (uint32_t)(rng_next(&rng) * 4294967296.0);
	}
	if (set >= 0) return settings_pick_like(settings, kind, -1, seed, used);
	return settings_pick(settings, seed, used);
}

/* Leaves only a set, if it can be chosen. */
static bool only_set(Settings *s, int set) {
	if (!set_is_offered(set)) return false;
	s->sets = s->own = 0;
	s->made_up = s->accent = s->its_own = false;
	settings_use(s, set, true);
	return true;
}

/* These are all that have any. */
bool kind_has_own(int kind) { return kind >= K_INDUSTRIAL && kind != K_GROWTH; }

Settings settings_for_making(const Settings *settings, int kind, int set) {
	Settings s = *settings;
	s.tone = TONE_OFF;
	s.kinds = kind < 0 ? ALL(KIND_COUNT) : (uint64_t)1 << kind;
	if (only_set(&s, set)) return s;
	const bool any = set != SET_ITS_OWN;
	s.sets = any ? ALL(SET_COUNT) : 0;
	s.own = any ? ALL_OWN : 0;
	s.made_up = s.accent = any;
	s.its_own = !any;
	for (int i = 0; kind < 0 && !any && i < KIND_COUNT; i++)
		if (!kind_has_own(i)) s.kinds &= ~((uint64_t)1 << i);
	return s;
}

Pattern settings_try(const Settings *settings, int kind, int set, uint64_t seed, uint64_t *used) {
	Settings s = *settings;
	s.kinds = (uint64_t)1 << kind;
	if (!only_set(&s, set)) set = -1;
	Pattern p = settings_pick_like(&s, kind, set, seed, used);
	*used = seed_exact(*used, p.set);
	return p;
}

static void set_bit(uint32_t *bits, int number, bool on) {
	*bits = on ? *bits | 1u << number : *bits & ~(1u << number);
}

bool settings_uses(const Settings *s, int set) {
	if (set < 0) return false;
	if (set < SET_COUNT) return s->sets >> set & 1;
	if (own_of_set(set) >= 0) return s->own >> own_of_set(set) & 1;
	return set == SET_MADE_UP ? s->made_up : set == SET_ACCENT && s->accent;
}

void settings_use(Settings *s, int set, bool on) {
	if (set >= 0 && set < SET_COUNT) set_bit(&s->sets, set, on);
	else if (own_of_set(set) >= 0) set_bit(&s->own, own_of_set(set), on);
	else if (set == SET_MADE_UP) s->made_up = on;
	else if (set == SET_ACCENT) s->accent = on;
}

int settings_sets(const Settings *s) {
	int count = 0;
	for (int set = 0; set < SET_NUMBERS; set++) count += settings_uses(s, set);
	return count;
}

uint32_t *settings_colors(Settings *s, int set) {
	return own_of_set(set) >= 0 ? s->own_colors[own_of_set(set)] : set == SET_ACCENT ? s->accent_colors : NULL;
}

#define SEED_BITS (((uint64_t)1 << 48) - 1) /* below the set, if one is kept */

const char *pattern_colors_name(const Pattern *p) { return colors_name(p->set); }

const char *colors_name(int set) {
	switch (set) {
	case SET_MADE_UP: return "Made-up colours";
	case SET_OWN: return "Your colours";
	case SET_OWN_MORE: return "Your colours 2";
	case SET_OWN_MORE + 1: return "Your colours 3";
	case SET_OWN_MORE + 2: return "Your colours 4";
	case SET_ACCENT: return "Accent colour";
	case SET_LINK: return "From a link";
	case SET_ITS_OWN: return "Its own colours";
	case SET_RETIRED: return WOODLAND.name;
	default: return SETS[set].name;
	}
}

_Static_assert(SET_NUMBERS < 0xff, "a set is kept in a seed's highest byte but one");

static bool is_kept_set(int set) { return set_is_offered(set) || set == SET_RETIRED || set == SET_ITS_OWN; }

uint64_t seed_exact(uint64_t seed, int set) {
	seed &= SEED_BITS;
	if (!is_kept_set(set)) return seed;
	return seed | (uint64_t)(set + 1) << 48;
}

bool seeds_alike(uint64_t a, uint64_t b) {
	if (a == b) return true;
	if (seed_is_link(a) || seed_is_link(b) || (seed_set_of(a) >= 0 && seed_set_of(b) >= 0)) return false;
	return (a & SEED_BITS) == (b & SEED_BITS);
}

int seed_set_of(uint64_t seed) {
	int set = (int)(seed >> 48 & 0xff) - 1;
	return is_kept_set(set) ? set : -1;
}

bool night_at(const Settings *s, int minute) {
	if (s->night_from <= s->night_to) return minute >= s->night_from && minute < s->night_to;
	return minute >= s->night_from || minute < s->night_to;
}

Look look_at(const Settings *s, int minute) {
	Look look = s->look;
	/* Also when it's as low as it goes by day, or it would make no difference. */
	if (s->night_dims && night_at(s, minute)) look.brightness = look.brightness * 60 / 100;
	return look;
}

int night_change_in(const Settings *s, int minute) {
	const int day = 24 * 60;
	int from = (s->night_from - minute + day - 1) % day + 1, to = (s->night_to - minute + day - 1) % day + 1;
	return from < to ? from : to;
}

/* Whether those of the user's own colours that are used are the same. */
static bool owns_alike(const Settings *a, const Settings *b) {
	for (int i = 0; i < OWN_COUNT; i++)
		if (a->own >> i & 1 && memcmp(a->own_colors[i], b->own_colors[i], sizeof a->own_colors[i])) return false;
	return true;
}

bool settings_look_alike(const Settings *a, const Settings *b) {
	return a->kinds == b->kinds && a->sets == b->sets && a->made_up == b->made_up && a->its_own == b->its_own &&
		a->own == b->own && owns_alike(a, b) &&
		a->accent == b->accent &&
		(!a->accent || !memcmp(a->accent_colors, b->accent_colors, sizeof a->accent_colors)) &&
		a->look.size == b->look.size && a->look.brightness == b->look.brightness &&
		a->look.strength == b->look.strength && a->span == b->span && a->night_dims == b->night_dims &&
		(!a->night_dims || (a->night_from == b->night_from && a->night_to == b->night_to));
}

void look_colors(Pattern *p, const Look *look) {
	if (look->brightness == 100 && look->strength == 100) return;
	for (int i = 0; i < p->color_count; i++) {
		Rgba *c = &p->colors[i];
		double grey = 0.2126 * c->r + 0.7152 * c->g + 0.0722 * c->b;
		uint8_t *parts[3] = {&c->r, &c->g, &c->b};
		for (int k = 0; k < 3; k++) {
			double v = (grey + (*parts[k] - grey) * look->strength / 100) * look->brightness / 100;
			*parts[k] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5);
		}
	}
}
