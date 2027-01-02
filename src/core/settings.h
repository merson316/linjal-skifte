#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdbool.h>
#include <stdint.h>

#include "pattern.h"

#define MINUTES_COUNT 8
#define SECONDS_COUNT 4
#define FADES_COUNT 3
extern const int MINUTES[MINUTES_COUNT]; /* between wallpapers, to choose from */
extern const int SECONDS[SECONDS_COUNT]; /* between pictures of the screensaver */
extern const int FADES[FADES_COUNT];     /* from one picture to the next, in milliseconds */

/* What a pattern's set is when its colours aren't from one. */
#define SET_MADE_UP SET_COUNT
#define SET_OWN (SET_COUNT + 1)
#define SET_ACCENT (SET_COUNT + 2)
/* The user's own colours are several sets of four. The others came later, after the numbers above
 * and those of pattern.h, as seeds are kept with these. */
#define OWN_COUNT 4
#define SET_OWN_MORE (SET_COUNT + 5)
#define SET_OWN_END (SET_OWN_MORE + OWN_COUNT - 1)
#define SET_NUMBERS (SET_ITS_OWN + 1) /* all of them, with three that can't be chosen */
_Static_assert(SET_ITS_OWN == SET_OWN_END, "each has a number of its own");
#define ALL_OWN ((1u << OWN_COUNT) - 1)
/* The set of one of them, by its place, and back: -1 if it's none. */
static inline int set_of_own(int place) { return place ? SET_OWN_MORE + place - 1 : SET_OWN; }
static inline int own_of_set(int set) {
	return set == SET_OWN ? 0 : set >= SET_OWN_MORE && set < SET_OWN_END ? set - SET_OWN_MORE + 1 : -1;
}
/* Whether it can be chosen, and so whether it has a tile. */
static inline bool set_is_offered(int set) { return (set >= 0 && set <= SET_ACCENT) || own_of_set(set) > 0; }

enum { SAVE_AS_MONITOR, SAVE_WIDE, SAVE_PHONE, SAVE_SHAPES_COUNT }; /* the shape of saved pictures */

/* How patterns are drawn, in percent of how Linjal draws them. */
typedef struct {
	int size, brightness, strength;
} Look;

#define SIZE_LEAST 50
#define SIZE_MOST 200
#define BRIGHTNESS_LEAST 40
#define BRIGHTNESS_MOST 100
#define STRENGTH_LEAST 0
#define STRENGTH_MOST 150

typedef struct {
	int wallpaper_minutes, saver_seconds;
	uint64_t kinds; /* which are used: a bit for each, by its number */
	uint32_t sets;  /* the same */
	bool made_up;         /* colours made up as well as from the sets */
	uint32_t own;         /* the user's own colours too: a bit for each four of them */
	uint32_t own_colors[OWN_COUNT][4]; /* 0xrrggbb, the background first */
	bool accent;            /* shades of Windows' accent colour too */
	uint32_t accent_colors[4]; /* as Windows has them now: filled in on loading, never saved */
	Look look;
	bool one_for_all; /* the same pattern on every monitor */
	int battery_waits; /* when changes wait: one of the BATTERYs */
	int lock_screen;   /* changes the lock screen's picture as well: one of the LOCKs */
	int save_shape;
	int fade_ms;
	bool paused;
	bool span;       /* one picture across all monitors */
	bool night_dims; /* dimmer from one minute of the day to another */
	int night_from, night_to;
	int hotkey;      /* for the next wallpaper: one of the HOTKEYs */
	int favourites;  /* how often they come back */
	bool updates;    /* looks for a new version once a week, and says so */
	int tone;        /* only light or dark patterns: one of the TONEs */
	bool dark_now;   /* whether Windows is dark: filled in on loading, never saved */
	bool all_desktops; /* the same on every virtual desktop */
	bool saver_span;   /* one picture of the screensaver across all monitors */
	bool its_own;      /* the colours a kind has for itself, whichever are chosen: or else only while no set is left out */
} Settings;

/* The numbers are those in settings.ini, where the first two were off and on up to 1.4. */
enum { BATTERY_NEVER, BATTERY_ALWAYS, BATTERY_SAVER, BATTERY_CHOICES };
enum { TONE_OFF, TONE_MATCH, TONE_LIGHT, TONE_DARK, TONE_CHOICES }; /* Match: as Windows is, the only one up to 1.7 */
enum { LOCK_OFF, LOCK_ITS_OWN, LOCK_SAME, LOCK_CHOICES };

/* With Win and Alt. N was all there was up to 1.4, and OneNote has it too. Windows 11 keeps W and most
 * others with Win+Alt to itself. */
enum { HOTKEY_NONE, HOTKEY_N, HOTKEY_S, HOTKEY_P, HOTKEY_CHOICES };

enum { FAVOURITES_NEVER, FAVOURITES_SOMETIMES, FAVOURITES_OFTEN, FAVOURITES_ONLY, FAVOURITES_CHOICES };
extern const int FAVOURITES_PERCENT[FAVOURITES_CHOICES]; /* of the changes that bring one back */

Settings settings_default(void);

/* Whether any colours are chosen, other than those that kinds have for themselves. */
bool settings_has_colors(const Settings *settings);
/* Whether there's something to draw, and colours to draw it in. With none chosen but kinds' own, those without any are in any of the sets. */
bool settings_possible(const Settings *settings);

/* Puts back the default of whatever can't be so, as when the file was changed by hand. */
/* Whether patterns are to be dark, if they're to be either. */
bool settings_wants_dark(const Settings *settings, bool windows_is_dark);
void settings_fix(Settings *settings);

/* The kinds and sets that were chosen before there were more of them: all of them stay all. */
void settings_from_old(uint64_t *kinds, uint32_t *sets);

/* The kinds that were chosen when there were `known` of them: if that was all, the new ones too. */
uint64_t settings_more_kinds(uint64_t kinds, int known);

/* A random pattern of the kinds and colours wanted. `used` is the seed it came from, which
 * gives the same one again (with the same settings). */
Pattern settings_pick(const Settings *settings, uint64_t seed, uint64_t *used);

/* Whether colours are chosen, by their set, and choosing them or not. */
bool settings_uses(const Settings *settings, int set);
void settings_use(Settings *settings, int set, bool on);
int settings_sets(const Settings *settings); /* how many are */

/* The colours that settings have for a set, if they're the user's own or the accent's; or else NULL. */
uint32_t *settings_colors(Settings *settings, int set);

/* What has been shown lately, the newest first. */
#define RECENT_COUNT 3
typedef struct {
	uint64_t seeds[RECENT_COUNT];
	int count;
} Recent;
void recent_add(Recent *recent, uint64_t seed);

/* The same for something new: of another kind and other colours than `others`, or if that can't be,
 * as little like them as can be found. The first of them matter most. */
Pattern settings_pick_unlike(const Settings *settings, uint64_t seed, const uint64_t *others,
	int count, uint64_t *used);

/* The same, of the kind and with the colours given, either of them -1 for any. If no such pattern can
 * be found it's of the kind at least. */
Pattern settings_pick_like(const Settings *settings, int kind, int set, uint64_t seed, uint64_t *used);

/* A pattern of the kind and colours given, whether they're chosen or not, to try them. `used` is
 * exact. Colours that seeds can't give, or -1, are any of those chosen. */
Pattern settings_try(const Settings *settings, int kind, int set, uint64_t seed, uint64_t *used);

/* The settings to pick another with, after a pattern of this kind and set: of the same kind in any of the colours chosen, or else
 * in the same colours and of any kind chosen. It's not the same again if there's something else. Colours that can't be
 * chosen, as a kind's own, are then any of those chosen. */
Settings settings_for_another(const Settings *settings, int kind, int set, bool same_kind);

/* A seed that stands for a link's pattern, kept by its number elsewhere. */
#define SEED_LINK ((uint64_t)0xff << 48)
static inline uint64_t seed_link(uint32_t number) { return SEED_LINK | number; }
static inline bool seed_is_link(uint64_t seed) { return (seed & SEED_LINK) == SEED_LINK; }

/* A seed as it's written in files, and back. There it says how many changes there had been when it
 * was thrown, so that the first ones, which say nothing, are read as such and no later change
 * makes another of it. */
static inline uint64_t seed_kept(uint64_t seed) {
	if (seed_is_link(seed)) return seed_link((uint32_t)seed); /* no throw gave it */
	uint64_t changes = seed >> 32 & 0xffff;
	return seed >> 48 << 48 | (uint32_t)seed | (changes < SEED_CHANGES ? SEED_CHANGES - changes : 0) << 32;
}

/* A seed that gives its pattern, with these colours, whatever is chosen. The set is kept above the
 * seed's version (bits 48 and on), and it's -1 if there's none. */
uint64_t seed_exact(uint64_t seed, int set);
/* Whether they're of one throw. One of them may be kept exact and the other not yet. */
bool seeds_alike(uint64_t a, uint64_t b);
int seed_set_of(uint64_t seed);

/* Dimmer at night, if wanted, by the minute of the day. */
Look look_at(const Settings *settings, int minute);
int night_change_in(const Settings *settings, int minute); /* minutes until night starts or ends */
bool night_at(const Settings *settings, int minute);

/* Whether what's on the screen would be drawn the same with both. */
bool settings_look_alike(const Settings *a, const Settings *b);

/* A pattern with its colours as bright and as strong as wanted. */
void look_colors(Pattern *pattern, const Look *look);

#endif
