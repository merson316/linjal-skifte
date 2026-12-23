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

/* Deletes a file, also when another program has it open for a moment. */
bool store_delete(const wchar_t *path);

bool store_exists(void); /* whether settings have ever been saved */
Settings store_load(void);
bool store_save(const Settings *settings);
bool store_save_tray(const Settings *settings); /* only what the tray's menu changes */

int64_t store_now(void);         /* seconds, UTC */
int64_t store_last_change(void); /* 0 if there's been none */
void store_set_last_change(int64_t when);
void store_set_by_hand(bool by_hand); /* whether the last change was asked for */
bool store_by_hand(void);

/* Values by name: what each monitor shows, and what was there before Skifte. Text that isn't
 * kept is empty. */
void store_get(const wchar_t *section, const wchar_t *name, wchar_t value[PATH_ROOM]);
bool store_set(const wchar_t *section, const wchar_t *name, const wchar_t *value);

/* The seeds of what a monitor shows and showed before. Setting another keeps the one there was;
 * going back drops the newest. */
bool store_seed(const wchar_t *monitor, uint64_t *seed);
void store_set_seed(const wchar_t *monitor, uint64_t seed);
void store_replace_seed(const wchar_t *monitor, uint64_t seed); /* without keeping the newest */
void store_recent(const wchar_t *monitor, Recent *recent); /* the newest of them */
bool store_seed_before(const wchar_t *monitor, uint64_t *seed);
void store_go_back(const wchar_t *monitor);
/* What was gone back from, to go forward to again: the next there is, and whether it's taken. */
bool store_ahead(const wchar_t *monitor, uint64_t *seed, bool take);
void store_forget_ahead(const wchar_t *monitor); /* once there's been something new */

/* Windows' accent colours when a monitor's picture was drawn: they can change after, even because of
 * it. Those given stay if none were kept. */
void store_set_accent(const wchar_t *monitor, const uint32_t colors[4]);
void store_accent(const wchar_t *monitor, uint32_t colors[4]);

bool store_any_seed(uint64_t *seed); /* what one of the monitors shows */
bool store_any_before(void);         /* whether one of them can go back */

/* A seed for the next change to use rather than a new one, once. */
void store_set_wanted(uint64_t seed);
bool store_take_wanted(uint64_t *seed);

uint64_t store_new_seed(void);

/* What a monitor has shown, the newest first. */
#define HISTORY_MOST 10
int store_history(const wchar_t *monitor, uint64_t seeds[HISTORY_MOST]);
/* What all the monitors there are show now, and then what they've shown, the newest first. */
#define LATELY_MOST 12
int store_lately(uint64_t seeds[LATELY_MOST]);
#define SAVER_SHOWN 4
void store_set_saver_shown(const uint64_t *seeds, int count);

/* What each monitor shows, for the tray's menu to name and to change one of them. */
#define SCREENS_MOST 8
#define SCREEN_KEY 17
enum { PLACE_ONLY, PLACE_LEFT, PLACE_RIGHT, PLACE_MIDDLE, PLACE_TOP, PLACE_BOTTOM, PLACE_NUMBERED };
typedef struct {
	wchar_t key[SCREEN_KEY]; /* by which it's named to other processes */
	int kind, set, place;    /* PLACE_NUMBERED is the first, and so on */
	bool any_before, is_favourite;
} Screen;
void store_key(const wchar_t *monitor, wchar_t key[SCREEN_KEY]);
void store_set_screens(const Screen *screens, int count);
int store_screens(Screen screens[SCREENS_MOST]);

/* The favourites: seeds that give their patterns whatever is chosen, the newest first. The most there
 * can be is only so that there's an end to them. */
#define FAVOURITES_MOST 300
#define FAVOURITES_FULL L"You can have up to 300. Remove some in the gallery first."
int store_favourites(uint64_t seeds[FAVOURITES_MOST]);
/* Adds those that aren't there yet, or takes them away: how many. None are added if there isn't room
 * for all, which is FAVOURITES_NO_ROOM. The settings are for the user's own colours and the accent's,
 * which are kept as they are now. */
#define FAVOURITES_NO_ROOM 1000
int store_change_favourites(const uint64_t *seeds, int count, bool on, const Settings *settings);
bool store_is_favourite(uint64_t seed);
/* Now and then, as the settings say, a favourite in place of something new: one that's not among the
 * others, or else not the last. */
bool store_bring_back(const Settings *settings, const uint64_t *others, int count, const uint64_t *last, uint64_t *seed);
void store_set_attached(wchar_t *const *monitors, int count); /* those that are there now */
bool store_shown_are_favourites(void); /* what the monitors show, by what's kept */

/* The kinds of pattern the user has seen, a bit each: those that came with an update aren't, until
 * they're tried. Before the tray has first started, all there are now. */
uint64_t store_kinds_seen(void);
void store_set_kinds_seen(uint64_t seen);
void store_note_kinds(void); /* at the tray's start: the first time, all there are now are seen */

/* Keeps a link's pattern, and gives a seed for it. False if it isn't a link to a pattern. */
#define LINK_TEXT_MOST 16384
bool store_add_link(const char *link, uint64_t *seed);

/* The pattern of any seed: as settings_pick, but a link's is its own. */
Pattern store_pick(const Settings *settings, uint64_t seed, uint64_t *used);

/* Lets a process that's started from the settings window go by what's chosen there, saved or not. */
bool store_share(const Settings *settings);
void store_use_shared(unsigned long process); /* the one that shared them */
/* What was shared, or else what's saved. */
Settings store_shared(void);

#endif
