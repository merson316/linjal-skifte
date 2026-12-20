#include "settings.h"

#include <string.h>

#include "num.h"

const int MINUTES[MINUTES_COUNT] = {1, 5, 15, 30, 60, 240, 720, 1440};
const int SECONDS[SECONDS_COUNT] = {10, 30, 60, 300};
const int FADES[FADES_COUNT] = {0, 1000, 3000};

#define ALL(count) ((1u << (count)) - 1)

Settings settings_default(void) {
	return (Settings){.wallpaper_minutes = 60, .saver_seconds = 30, .kinds = ALL(KIND_COUNT),
		.sets = ALL(SET_COUNT), .own_colors = {0x10243d, 0x2a6f97, 0x61b8c4, 0xf2e3c6},
		.accent_colors = {0x001a68, 0x0078d4, 0x4cc2ff, 0x99ebff},
		.look = {100, 100, 100}, .fade_ms = 1000};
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

void settings_fix(Settings *s) {
	Settings usual = settings_default();
	if (!among(MINUTES, MINUTES_COUNT, s->wallpaper_minutes))
		s->wallpaper_minutes = usual.wallpaper_minutes;
	if (!among(SECONDS, SECONDS_COUNT, s->saver_seconds)) s->saver_seconds = usual.saver_seconds;
	s->kinds &= usual.kinds;
	s->sets &= usual.sets;
	if (!s->kinds) s->kinds = usual.kinds;
	if (!s->sets && !s->made_up && !s->own && !s->accent) s->sets = usual.sets;
	for (int i = 0; i < 4; i++) {
		s->own_colors[i] &= 0xffffff;
		s->accent_colors[i] &= 0xffffff;
	}
	hold(&s->look.size, SIZE_LEAST, SIZE_MOST);
	hold(&s->look.brightness, BRIGHTNESS_LEAST, BRIGHTNESS_MOST);
	hold(&s->look.strength, STRENGTH_LEAST, STRENGTH_MOST);
	if (s->save_shape < 0 || s->save_shape >= SAVE_SHAPES_COUNT) s->save_shape = SAVE_AS_MONITOR;
	if (!among(FADES, FADES_COUNT, s->fade_ms)) s->fade_ms = usual.fade_ms;
}

void settings_from_old(uint32_t *kinds, uint32_t *sets) {
	*kinds = *kinds == ALL(OLD_KIND_COUNT) ? ALL(KIND_COUNT) : *kinds & ALL(OLD_KIND_COUNT);
	/* Woodland, the second, has gone. */
	if (*sets == ALL(OLD_SET_COUNT)) *sets = ALL(SET_COUNT);
	else *sets = (*sets & 1) | (*sets & ALL(OLD_SET_COUNT)) >> 2 << 1;
}

/* Whether a set is wanted, by its number. The one that has gone is while nothing's left out. */
static bool wants_set(const Settings *s, int set) {
	return set == SET_RETIRED ? s->sets == ALL(SET_COUNT) : s->sets >> set & 1;
}

/* Which colours a seed gives when there are others than the sets: a set's number, SET_MADE_UP,
 * SET_OWN or SET_ACCENT. An old one has the sets there were, and no accent colour. */
static int colors_of(const Settings *s, uint64_t seed) {
	static const int OLD_SETS[OLD_SET_COUNT] = {0, SET_RETIRED, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
	bool old = seed >= SEED_FIRST;
	Rng rng = rng_make((double)(uint32_t)seed * 7001 + 3);
	int wanted = 0, choices[SET_COUNT + 3];
	for (int i = 0; i < (old ? OLD_SET_COUNT : SET_COUNT); i++) {
		int set = old ? OLD_SETS[i] : i;
		if (wants_set(s, set)) choices[wanted++] = set;
	}
	if (s->made_up) choices[wanted++] = SET_MADE_UP;
	if (s->own) choices[wanted++] = SET_OWN;
	if (s->accent && !old) choices[wanted++] = SET_ACCENT;
	return wanted ? choices[(int)(rng_next(&rng) * wanted)] : -1;
}

static Rgba of_number(uint32_t rgb) {
	return (Rgba){(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb, 255};
}

/* The pattern of a seed, if it's one that's wanted. */
static bool fits(const Settings *s, uint64_t seed, Pattern *p) {
	*p = pattern_of(seed);
	bool others = s->made_up || s->own || s->accent;
	int choice = others ? colors_of(s, seed) : p->set;
	bool from_set = choice < SET_COUNT || choice == SET_RETIRED;
	if (choice < 0 || !(s->kinds >> p->kind & 1) || (from_set && !wants_set(s, p->set))) return false;
	/* A seed comes with one of the sets. Holding the other colours to one of them too gives them
	 * the same chance as each set that's wanted. */
	if (others && p->set != (from_set ? choice : 0)) return false;
	if (from_set) return true;
	p->set = choice;
	p->color_count = 4;
	if (p->share_count) {
		for (int i = p->share_count; i < 4; i++) p->shares[i] = 1;
		p->share_count = 4;
	}
	memset(p->colors, 0, sizeof p->colors);
	if (choice == SET_MADE_UP) pattern_made_up_colors((uint32_t)seed, p->colors);
	else
		for (int i = 0; i < 4; i++)
			p->colors[i] = of_number((choice == SET_OWN ? s->own_colors : s->accent_colors)[i]);
	return true;
}

Pattern settings_pick(const Settings *settings, uint64_t seed, uint64_t *used) {
	Settings s = *settings;
	settings_fix(&s);
	Pattern p;
	Rng rng = rng_make((uint32_t)seed);
	while (!fits(&s, seed, &p)) seed = (uint32_t)(rng_next(&rng) * 4294967296.0);
	*used = seed;
	return p;
}

bool settings_look_alike(const Settings *a, const Settings *b) {
	return a->kinds == b->kinds && a->sets == b->sets && a->made_up == b->made_up &&
		a->own == b->own && (!a->own || !memcmp(a->own_colors, b->own_colors, sizeof a->own_colors)) &&
		a->accent == b->accent &&
		(!a->accent || !memcmp(a->accent_colors, b->accent_colors, sizeof a->accent_colors)) &&
		a->look.size == b->look.size && a->look.brightness == b->look.brightness &&
		a->look.strength == b->look.strength;
}

Pattern look_colors(Pattern p, const Look *look) {
	if (look->brightness == 100 && look->strength == 100) return p;
	for (int i = 0; i < p.color_count; i++) {
		Rgba *c = &p.colors[i];
		double grey = 0.2126 * c->r + 0.7152 * c->g + 0.0722 * c->b;
		uint8_t *parts[3] = {&c->r, &c->g, &c->b};
		for (int k = 0; k < 3; k++) {
			double v = (grey + (*parts[k] - grey) * look->strength / 100) * look->brightness / 100;
			*parts[k] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v + 0.5);
		}
	}
	return p;
}
