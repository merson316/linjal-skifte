#include "store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "core/link.h"
#include "core/worth.h"
#include "ui.h"

bool store_path(const wchar_t *name, wchar_t path[PATH_ROOM]) {
	wchar_t base[PATH_ROOM];
	DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", base, PATH_ROOM);
	if (length == 0 || length >= PATH_ROOM) return false;
	if (_snwprintf(path, PATH_ROOM, L"%ls\\" APP_NAME, base) < 0) return false;
	if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
	int written = _snwprintf(path, PATH_ROOM, L"%ls\\" APP_NAME L"\\%ls", base, name);
	return written > 0 && written < PATH_ROOM;
}

/* An INI file that begins with this mark is kept in UTF-16, so any name can be in it. */
static void mark_as_unicode(const wchar_t *path) {
	HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE) return;
	DWORD written;
	WriteFile(file, "\xff\xfe", 2, &written, NULL);
	CloseHandle(file);
}

/* Whether to try once more, after a moment: another program, such as a virus scanner, has the file open just now.
 * To be asked right after what failed. */
static bool try_again(int tries) {
	if (GetLastError() != ERROR_SHARING_VIOLATION || tries >= 20) return false;
	Sleep(25);
	return true;
}

bool store_delete(const wchar_t *path) {
	int tries = 0;
	while (!DeleteFileW(path))
		if (!try_again(tries++)) return false;
	return true;
}

static bool put(const wchar_t *file, const wchar_t *section, const wchar_t *name,
	const wchar_t *value) {
	wchar_t path[PATH_ROOM];
	if (!store_path(file, path)) return false;
	mark_as_unicode(path);
	int tries = 0;
	while (!WritePrivateProfileStringW(section, name, value, path))
		if (!try_again(tries++)) return false;
	return true;
}

static void get(const wchar_t *file, const wchar_t *section, const wchar_t *name,
	wchar_t value[PATH_ROOM]) {
	wchar_t path[PATH_ROOM];
	value[0] = 0;
	if (store_path(file, path)) GetPrivateProfileStringW(section, name, L"", value, PATH_ROOM, path);
}

static bool put_number(const wchar_t *file, const wchar_t *section, const wchar_t *name,
	int64_t value) {
	wchar_t text[32];
	_snwprintf(text, ARRAYSIZE(text), L"%I64d", (long long)value);
	return put(file, section, name, text);
}

/* `missing` if there's none, or it doesn't begin as a number. */
static int64_t get_number(const wchar_t *file, const wchar_t *section, const wchar_t *name,
	int64_t missing) {
	wchar_t text[PATH_ROOM], *end;
	get(file, section, name, text);
	int64_t value = _wcstoi64(text, &end, 10);
	return end == text ? missing : value;
}

static const wchar_t SETTINGS[] = L"settings.ini", STATE[] = L"state.ini", MAIN[] = L"settings";
static const wchar_t MONITORS[] = L"monitors";

/* The user's own colours are counted on from one four to the next. */
static void own_name(int place, int color, wchar_t name[16]) { _snwprintf(name, 16, L"own-%d", place * 4 + color + 1); }

bool store_exists(void) {
	wchar_t path[PATH_ROOM];
	return store_path(SETTINGS, path) && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

Settings store_load(void) {
	Settings s = settings_default();
	s.wallpaper_minutes = (int)get_number(SETTINGS, MAIN, L"minutes", s.wallpaper_minutes);
	s.saver_seconds = (int)get_number(SETTINGS, MAIN, L"seconds", s.saver_seconds);
	/* The first version, with fewer of both, kept them by other names. Its own stay as they are: its
	 * screensaver may still be in System32. */
	uint64_t kinds = (uint64_t)get_number(SETTINGS, MAIN, L"patterns", (1 << OLD_KIND_COUNT) - 1);
	uint32_t sets = (uint32_t)get_number(SETTINGS, MAIN, L"colours", (1 << OLD_SET_COUNT) - 1);
	settings_from_old(&kinds, &sets);
	s.kinds = (uint64_t)get_number(SETTINGS, MAIN, L"kinds", (int64_t)kinds);
	s.kinds = settings_more_kinds(s.kinds, (int)get_number(SETTINGS, MAIN, L"kinds-known", V13_KIND_COUNT));
	s.sets = (uint32_t)get_number(SETTINGS, MAIN, L"sets", sets);
	s.made_up = get_number(SETTINGS, MAIN, L"made-up", s.made_up) != 0;
	s.own = (uint32_t)get_number(SETTINGS, MAIN, L"own", s.own); /* up to 1.4 only the first, so 0 or 1 */
	for (int k = 0; k < OWN_COUNT; k++)
		for (int i = 0; i < 4; i++) {
			wchar_t name[16];
			own_name(k, i, name);
			s.own_colors[k][i] = (uint32_t)get_number(SETTINGS, MAIN, name, s.own_colors[k][i]);
		}
	s.accent = get_number(SETTINGS, MAIN, L"accent", s.accent) != 0;
	ui_accent_shades(s.accent_colors);
	s.look.size = (int)get_number(SETTINGS, MAIN, L"size", s.look.size);
	s.look.brightness = (int)get_number(SETTINGS, MAIN, L"brightness", s.look.brightness);
	s.look.strength = (int)get_number(SETTINGS, MAIN, L"strength", s.look.strength);
	s.one_for_all = get_number(SETTINGS, MAIN, L"one-for-all", s.one_for_all) != 0;
	s.battery_waits = (int)get_number(SETTINGS, MAIN, L"battery-waits", s.battery_waits);
	/* Not the default: it's nobody's choice until the settings have been seen. */
	s.lock_screen = (int)get_number(SETTINGS, MAIN, L"lock-screen", LOCK_OFF);
	s.save_shape = (int)get_number(SETTINGS, MAIN, L"save-shape", s.save_shape);
	s.fade_ms = (int)get_number(SETTINGS, MAIN, L"fade", s.fade_ms);
	s.paused = get_number(SETTINGS, MAIN, L"paused", s.paused) != 0;
	s.span = get_number(SETTINGS, MAIN, L"span", s.span) != 0;
	s.night_dims = get_number(SETTINGS, MAIN, L"night-dims", s.night_dims) != 0;
	s.hotkey = (int)get_number(SETTINGS, MAIN, L"hotkey", s.hotkey);
	s.night_from = (int)get_number(SETTINGS, MAIN, L"night-from", s.night_from);
	s.night_to = (int)get_number(SETTINGS, MAIN, L"night-to", s.night_to);
	s.favourites = (int)get_number(SETTINGS, MAIN, L"favourites", s.favourites);
	s.updates = get_number(SETTINGS, MAIN, L"updates", s.updates) != 0;
	s.tone = (int)get_number(SETTINGS, MAIN, L"by-mode", s.tone);
	s.dark_now = ui_is_dark();
	s.all_desktops = get_number(SETTINGS, MAIN, L"all-desktops", s.all_desktops) != 0;
	s.saver_span = get_number(SETTINGS, MAIN, L"saver-span", s.saver_span) != 0;
	s.its_own = get_number(SETTINGS, MAIN, L"its-own-colours", s.its_own) != 0;
	settings_fix(&s);
	return s;
}

bool store_save(const Settings *s) {
	for (int i = 0; i < OWN_COUNT * 4; i++) {
		wchar_t name[16];
		own_name(i / 4, i % 4, name);
		if (!put_number(SETTINGS, MAIN, name, s->own_colors[i / 4][i % 4])) return false;
	}
	return put_number(SETTINGS, MAIN, L"minutes", s->wallpaper_minutes) &&
		put_number(SETTINGS, MAIN, L"seconds", s->saver_seconds) &&
		put_number(SETTINGS, MAIN, L"kinds", (int64_t)s->kinds) &&
		put_number(SETTINGS, MAIN, L"kinds-known", KIND_COUNT) &&
		put_number(SETTINGS, MAIN, L"sets", s->sets) &&
		put_number(SETTINGS, MAIN, L"made-up", s->made_up) &&
		put_number(SETTINGS, MAIN, L"own", s->own) &&
		put_number(SETTINGS, MAIN, L"accent", s->accent) &&
		put_number(SETTINGS, MAIN, L"size", s->look.size) &&
		put_number(SETTINGS, MAIN, L"brightness", s->look.brightness) &&
		put_number(SETTINGS, MAIN, L"strength", s->look.strength) &&
		put_number(SETTINGS, MAIN, L"one-for-all", s->one_for_all) &&
		put_number(SETTINGS, MAIN, L"battery-waits", s->battery_waits) &&
		put_number(SETTINGS, MAIN, L"lock-screen", s->lock_screen) &&
		put_number(SETTINGS, MAIN, L"save-shape", s->save_shape) &&
		put_number(SETTINGS, MAIN, L"fade", s->fade_ms) &&
		put_number(SETTINGS, MAIN, L"paused", s->paused) &&
		put_number(SETTINGS, MAIN, L"span", s->span) &&
		put_number(SETTINGS, MAIN, L"night-dims", s->night_dims) &&
		put_number(SETTINGS, MAIN, L"hotkey", s->hotkey) &&
		put_number(SETTINGS, MAIN, L"night-from", s->night_from) &&
		put_number(SETTINGS, MAIN, L"night-to", s->night_to) &&
		put_number(SETTINGS, MAIN, L"favourites", s->favourites) &&
		put_number(SETTINGS, MAIN, L"updates", s->updates) &&
		put_number(SETTINGS, MAIN, L"by-mode", s->tone) &&
		put_number(SETTINGS, MAIN, L"all-desktops", s->all_desktops) &&
		put_number(SETTINGS, MAIN, L"saver-span", s->saver_span) &&
		put_number(SETTINGS, MAIN, L"its-own-colours", s->its_own);
}

bool store_save_tray(const Settings *s) {
	return put_number(SETTINGS, MAIN, L"minutes", s->wallpaper_minutes) && put_number(SETTINGS, MAIN, L"paused", s->paused);
}

int64_t store_now(void) {
	FILETIME time;
	GetSystemTimeAsFileTime(&time);
	return (int64_t)(((uint64_t)time.dwHighDateTime << 32 | time.dwLowDateTime) / 10000000) -
		11644473600;
}

void store_set_by_hand(bool by_hand) { put(STATE, L"state", L"by-hand", by_hand ? L"1" : NULL); }

bool store_by_hand(void) { return get_number(STATE, L"state", L"by-hand", 0) != 0; }

int64_t store_last_change(void) { return get_number(STATE, L"state", L"changed", 0); }

void store_set_last_change(int64_t when) { put_number(STATE, L"state", L"changed", when); }

void store_get(const wchar_t *section, const wchar_t *name, wchar_t value[PATH_ROOM]) {
	get(STATE, section, name, value);
}

bool store_set(const wchar_t *section, const wchar_t *name, const wchar_t *value) {
	return put(STATE, section, name, value);
}

/* A monitor's name can hold an equals sign, which would end it in an INI file. */
static void as_key(const wchar_t *monitor, wchar_t key[32]) {
	uint64_t hash = 14695981039346656037u;
	for (; *monitor; monitor++) hash = (hash ^ (uint16_t)*monitor) * 1099511628211u;
	_snwprintf(key, 32, L"%016I64x", (unsigned long long)hash);
}

/* A monitor's seeds are kept as numbers with spaces between, the newest first. */
#define SEEDS_MOST HISTORY_MOST

static int seeds_up_to(const wchar_t *text, uint64_t *seeds, int most) {
	int count = 0;
	for (wchar_t *end; count < most; text = end) {
		uint64_t seed = _wcstoui64(text, &end, 10);
		if (end == text) break;
		seeds[count++] = seed_kept(seed);
	}
	return count;
}

static int seeds_of(const wchar_t *text, uint64_t seeds[SEEDS_MOST]) { return seeds_up_to(text, seeds, SEEDS_MOST); }

static void text_of_seeds(const uint64_t *seeds, int count, wchar_t *text, size_t room) {
	text[0] = 0;
	for (int i = 0, at = 0; i < count; i++)
		at += _snwprintf(&text[at], room - (size_t)at, i ? L" %I64u" : L"%I64u", (unsigned long long)seed_kept(seeds[i]));
}

static int get_seeds(const wchar_t *monitor, uint64_t seeds[SEEDS_MOST]) {
	wchar_t key[32], text[PATH_ROOM];
	as_key(monitor, key);
	get(STATE, MONITORS, key, text);
	return seeds_of(text, seeds);
}

static void put_seeds(const wchar_t *monitor, const uint64_t *seeds, int count) {
	wchar_t key[32], text[SEEDS_MOST * 22];
	as_key(monitor, key);
	text_of_seeds(seeds, count, text, ARRAYSIZE(text));
	put(STATE, MONITORS, key, text);
}

bool store_seed(const wchar_t *monitor, uint64_t *seed) {
	uint64_t seeds[SEEDS_MOST] = {0};
	int count = get_seeds(monitor, seeds);
	*seed = seeds[0];
	return count > 0;
}

void store_set_seed(const wchar_t *monitor, uint64_t seed) {
	uint64_t seeds[SEEDS_MOST + 1];
	int count = get_seeds(monitor, &seeds[1]);
	if (count > 0 && seeds[1] == seed) return;
	seeds[0] = seed;
	put_seeds(monitor, seeds, count < SEEDS_MOST ? count + 1 : SEEDS_MOST);
}

void store_replace_seed(const wchar_t *monitor, uint64_t seed) {
	uint64_t seeds[SEEDS_MOST];
	int count = get_seeds(monitor, seeds);
	seeds[0] = seed;
	put_seeds(monitor, seeds, count > 0 ? count : 1);
}

int store_history(const wchar_t *monitor, uint64_t seeds[HISTORY_MOST]) { return get_seeds(monitor, seeds); }

void store_recent(const wchar_t *monitor, Recent *recent) {
	uint64_t seeds[SEEDS_MOST];
	int count = get_seeds(monitor, seeds);
	*recent = (Recent){0};
	for (int i = count < RECENT_COUNT ? count : RECENT_COUNT; i > 0; i--) recent_add(recent, seeds[i - 1]);
}

bool store_seed_before(const wchar_t *monitor, uint64_t *seed) {
	uint64_t seeds[SEEDS_MOST] = {0};
	int count = get_seeds(monitor, seeds);
	*seed = seeds[1];
	return count > 1;
}

static const wchar_t AHEAD[] = L"ahead"; /* what was gone back from, the last first */

void store_go_back(const wchar_t *monitor) {
	uint64_t seeds[SEEDS_MOST], ahead[SEEDS_MOST + 1];
	wchar_t key[32], text[PATH_ROOM];
	int count = get_seeds(monitor, seeds);
	if (count < 2) return;
	as_key(monitor, key);
	get(STATE, AHEAD, key, text);
	ahead[0] = seeds[0];
	int kept = seeds_of(text, &ahead[1]) + 1;
	text_of_seeds(ahead, kept < SEEDS_MOST ? kept : SEEDS_MOST, text, ARRAYSIZE(text));
	put(STATE, AHEAD, key, text);
	put_seeds(monitor, &seeds[1], count - 1);
}

bool store_ahead(const wchar_t *monitor, uint64_t *seed, bool take) {
	uint64_t ahead[SEEDS_MOST];
	wchar_t key[32], text[PATH_ROOM];
	as_key(monitor, key);
	get(STATE, AHEAD, key, text);
	int count = seeds_of(text, ahead);
	if (!count) return false;
	*seed = ahead[0];
	if (!take) return true;
	text_of_seeds(&ahead[1], count - 1, text, ARRAYSIZE(text));
	put(STATE, AHEAD, key, count > 1 ? text : NULL);
	return true;
}

void store_forget_ahead(const wchar_t *monitor) {
	wchar_t key[32];
	as_key(monitor, key);
	put(STATE, AHEAD, key, NULL);
}

void store_key(const wchar_t *monitor, wchar_t key[SCREEN_KEY]) {
	wchar_t whole[32];
	as_key(monitor, whole);
	lstrcpynW(key, whole, SCREEN_KEY);
}

/* A line for each: its key, the kind and colours it shows, by number, and its place. */
void store_set_screens(const Screen *screens, int count) {
	put(STATE, L"screens", NULL, NULL);
	for (int i = 0; i < count; i++) {
		wchar_t name[8], text[64];
		_snwprintf(name, ARRAYSIZE(name), L"%d", i);
		_snwprintf(text, ARRAYSIZE(text), L"%ls %d %d %d", screens[i].key, screens[i].kind, screens[i].set, screens[i].place);
		put(STATE, L"screens", name, text);
	}
}

int store_screens(Screen screens[SCREENS_MOST]) {
	int count = 0;
	for (; count < SCREENS_MOST; count++) {
		wchar_t name[8], text[PATH_ROOM], *end;
		Screen *one = &screens[count];
		_snwprintf(name, ARRAYSIZE(name), L"%d", count);
		get(STATE, L"screens", name, text);
		if (wcslen(text) < SCREEN_KEY || text[SCREEN_KEY - 1] != L' ') break;
		*one = (Screen){0};
		wcsncpy(one->key, text, SCREEN_KEY - 1);
		one->kind = (int)wcstol(&text[SCREEN_KEY], &end, 10);
		one->set = (int)wcstol(end, &end, 10);
		one->place = (int)wcstol(end, &end, 10);
		if (one->kind < 0 || one->kind >= KIND_COUNT || one->set < 0 || one->set >= SET_NUMBERS || one->place < 0) break;
		uint64_t seeds[SEEDS_MOST];
		get(STATE, MONITORS, one->key, text);
		int had = seeds_of(text, seeds);
		one->any_before = had > 1;
		one->is_favourite = had && store_is_favourite(seeds[0]);
	}
	return count;
}

void store_set_accent(const wchar_t *monitor, const uint32_t colors[4]) {
	wchar_t key[32], text[48];
	as_key(monitor, key);
	_snwprintf(text, ARRAYSIZE(text), L"%lu %lu %lu %lu", (unsigned long)colors[0],
		(unsigned long)colors[1], (unsigned long)colors[2], (unsigned long)colors[3]);
	put(STATE, L"accents", key, text);
}

void store_accent(const wchar_t *monitor, uint32_t colors[4]) {
	wchar_t key[32], text[PATH_ROOM], *at = text, *end;
	uint32_t read[4];
	as_key(monitor, key);
	get(STATE, L"accents", key, text);
	for (int i = 0; i < 4; i++, at = end) {
		read[i] = (uint32_t)wcstoul(at, &end, 10) & 0xffffff;
		if (end == at) return;
	}
	memcpy(colors, read, sizeof read);
}

/* Whether a line of [monitors] is of one that's there now, as far as that's known. Those that Windows
 * remembers from before stay in the file, for when they come back. */
static bool is_line_attached(const wchar_t *line, const wchar_t *value, const wchar_t *attached) {
	wchar_t key[20] = L"";
	if (value && value - line < 20) wcsncpy(key, line, (size_t)(value - line));
	return value && (!*attached || (*key && wcsstr(attached, key)));
}

#define MONITORS_ROOM 16384 /* for all of [monitors] */

/* The most seeds that any monitor has, and the newest of its. */
static int most_seeds(uint64_t *newest) {
	wchar_t path[PATH_ROOM], all[MONITORS_ROOM], attached[PATH_ROOM];
	int most = 0;
	get(STATE, L"state", L"attached", attached);
	*newest = 0;
	if (!store_path(STATE, path)) return 0;
	GetPrivateProfileSectionW(MONITORS, all, ARRAYSIZE(all), path);
	for (const wchar_t *line = all; *line; line += wcslen(line) + 1) {
		const wchar_t *value = wcschr(line, L'=');
		uint64_t seeds[SEEDS_MOST];
		int count = is_line_attached(line, value, attached) ? seeds_of(value + 1, seeds) : 0;
		if (count <= most) continue;
		most = count;
		*newest = seeds[0];
	}
	return most;
}

void store_set_saver_shown(const uint64_t *seeds, int count) {
	wchar_t text[SAVER_SHOWN * 22];
	text_of_seeds(seeds, count < SAVER_SHOWN ? count : SAVER_SHOWN, text, ARRAYSIZE(text));
	put(STATE, L"state", L"saver-shown", text);
}

int store_lately(uint64_t lately[LATELY_MOST]) {
	enum { MONITORS_MOST = 32 };
	wchar_t path[PATH_ROOM], all[MONITORS_ROOM], attached[PATH_ROOM];
	uint64_t seeds[MONITORS_MOST][SEEDS_MOST];
	int counts[MONITORS_MOST], monitors = 0, count = 0;
	if (!store_path(STATE, path)) return 0;
	get(STATE, L"state", L"attached", attached);
	GetPrivateProfileSectionW(MONITORS, all, ARRAYSIZE(all), path);
	for (const wchar_t *line = all; *line && monitors < MONITORS_MOST; line += wcslen(line) + 1) {
		const wchar_t *value = wcschr(line, L'=');
		if (is_line_attached(line, value, attached)) counts[monitors] = seeds_of(value + 1, seeds[monitors]), monitors++;
	}
	/* Then what the screensaver showed when it was last seen: it can't be kept from there. */
	wchar_t text[PATH_ROOM];
	uint64_t saver[SAVER_SHOWN];
	get(STATE, L"state", L"saver-shown", text);
	int saver_count = seeds_up_to(text, saver, SAVER_SHOWN);
	for (int age = 0; age < SEEDS_MOST; age++) {
		for (int i = 0; age == 1 && i < saver_count && count < LATELY_MOST; i++) {
			bool again = false;
			for (int k = 0; k < count; k++) again |= seeds_alike(lately[k], saver[i]);
			if (!again) lately[count++] = saver[i];
		}
		for (int i = 0; i < monitors && count < LATELY_MOST; i++) {
			bool again = age >= counts[i];
			for (int k = 0; k < count && !again; k++) again = seeds_alike(lately[k], seeds[i][age]);
			if (!again) lately[count++] = seeds[i][age];
		}
	}
	return count;
}

bool store_any_seed(uint64_t *seed) { return most_seeds(seed) > 0; }

void store_set_attached(wchar_t *const *monitors, int count) {
	wchar_t text[PATH_ROOM] = L"", key[32];
	for (int i = 0; i < count && i < 40; i++) {
		as_key(monitors[i], key);
		wcscat(text, key);
		wcscat(text, L" ");
	}
	put(STATE, L"state", L"attached", text);
}

bool store_shown_are_favourites(void) {
	wchar_t path[PATH_ROOM], all[MONITORS_ROOM], attached[PATH_ROOM];
	get(STATE, L"state", L"attached", attached);
	int shown = 0, known = 0;
	if (!store_path(STATE, path)) return false;
	GetPrivateProfileSectionW(MONITORS, all, ARRAYSIZE(all), path);
	for (const wchar_t *line = all; *line; line += wcslen(line) + 1) {
		const wchar_t *value = wcschr(line, L'=');
		uint64_t seeds[SEEDS_MOST];
		if (!is_line_attached(line, value, attached) || !seeds_of(value + 1, seeds)) continue;
		shown++;
		known += store_is_favourite(seeds[0]);
	}
	return shown && known == shown;
}

bool store_any_before(void) {
	uint64_t newest;
	return most_seeds(&newest) > 1;
}

void store_set_wanted(uint64_t seed) { put_number(STATE, L"state", L"wanted", (int64_t)seed_kept(seed)); }

bool store_take_wanted(uint64_t *seed) {
	int64_t wanted = get_number(STATE, L"state", L"wanted", -1);
	if (wanted < 0) return false;
	*seed = seed_kept((uint64_t)wanted);
	put(STATE, L"state", L"wanted", NULL);
	return true;
}

/* --- Favourites, and the patterns of links --- */

static const wchar_t FAVOURITES[] = L"favourites.txt"; /* a seed on each line */
#define FAVOURITES_ROOM (FAVOURITES_MOST * (22 + 4 * 9) + 1)

typedef struct {
	uint64_t seed;
	/* Your own colours or the accent's as they were: those that a seed doesn't give itself. */
	bool has_colors;
	uint32_t colors[4];
} Favourite;

/* Where settings have the colours of a seed, if they're ones that change; or else NULL. */
static uint32_t *changing_colors(Settings *settings, uint64_t seed) {
	return seed_is_link(seed) ? NULL : settings_colors(settings, seed_set_of(seed));
}

static int read_favourites(Favourite list[FAVOURITES_MOST]) {
	wchar_t path[PATH_ROOM], old[PATH_ROOM];
	DWORD length = 0;
	HANDLE file = store_path(FAVOURITES, path) ? CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
		NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL) : INVALID_HANDLE_VALUE;
	if (file == INVALID_HANDLE_VALUE) {
		/* Up to 1.4 they were a line in state.ini, with room for 12. */
		uint64_t seeds[SEEDS_MOST + 2];
		get(STATE, L"state", L"favourites", old);
		int count = seeds_up_to(old, seeds, ARRAYSIZE(seeds));
		for (int i = 0; i < count; i++) list[i] = (Favourite){.seed = seeds[i]};
		return count;
	}
	char *text = malloc(FAVOURITES_ROOM);
	if (!text || !ReadFile(file, text, FAVOURITES_ROOM - 1, &length, NULL)) length = 0;
	CloseHandle(file);
	if (text) text[length] = 0;
	int count = 0;
	for (char *at = text, *end; at && *at && count < FAVOURITES_MOST;) {
		uint64_t seed = _strtoui64(at, &end, 10);
		if (end == at) break;
		Favourite one = {.seed = seed_kept(seed), .has_colors = true};
		for (int i = 0; i < 4; i++) {
			while (*end == ' ') end++;
			one.has_colors &= *end >= '0' && *end <= '9';
			if (one.has_colors) one.colors[i] = (uint32_t)strtoul(end, &end, 10) & 0xffffff;
		}
		list[count++] = one;
		at = strchr(end, '\n');
	}
	free(text);
	return count;
}

/* Written beside it and then put in its place, so that none are lost if this is cut short. */
static bool write_favourites(const Favourite *list, int count) {
	wchar_t path[PATH_ROOM], made[PATH_ROOM];
	int length = 0;
	DWORD written;
	char *text = malloc(FAVOURITES_ROOM);
	if (!text || !store_path(FAVOURITES, path) || !store_path(L"favourites.new", made)) {
		free(text);
		return false;
	}
	for (int i = 0; i < count; i++) {
		length += snprintf(&text[length], FAVOURITES_ROOM - (size_t)length, "%llu", (unsigned long long)seed_kept(list[i].seed));
		for (int k = 0; k < 4 && list[i].has_colors; k++)
			length += snprintf(&text[length], FAVOURITES_ROOM - (size_t)length, " %lu", (unsigned long)list[i].colors[k]);
		length += snprintf(&text[length], FAVOURITES_ROOM - (size_t)length, "\r\n");
	}
	HANDLE file = CreateFileW(made, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	bool done = file != INVALID_HANDLE_VALUE && WriteFile(file, text, (DWORD)length, &written, NULL) && written == (DWORD)length;
	if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
	free(text);
	/* Another process may be reading it just now. */
	for (int tries = 0; done && !MoveFileExW(made, path, MOVEFILE_REPLACE_EXISTING); tries++) {
		if (tries == 20) done = false;
		else Sleep(25);
	}
	if (!done) DeleteFileW(made);
	else put(STATE, L"state", L"favourites", NULL);
	return done;
}

int store_favourites(uint64_t seeds[FAVOURITES_MOST]) {
	Favourite list[FAVOURITES_MOST];
	int count = read_favourites(list);
	for (int i = 0; i < count; i++) seeds[i] = list[i].seed;
	return count;
}

int store_change_favourites(const uint64_t *seeds, int count, bool on, const Settings *settings) {
	/* The tray's menu and the settings may both be at it. */
	HANDLE turn = CreateMutexW(NULL, FALSE, L"Local\\SkifteFavourites");
	if (turn) WaitForSingleObject(turn, 5000);
	Favourite was[FAVOURITES_MOST], now[FAVOURITES_MOST];
	int had = read_favourites(was), kept = 0, changed = 0;
	bool room = true;
	for (int i = 0; on && i < count; i++) {
		bool known = false;
		for (int k = 0; k < had; k++) known |= seeds_alike(was[k].seed, seeds[i]);
		for (int k = 0; k < kept; k++) known |= seeds_alike(now[k].seed, seeds[i]);
		if (known) continue;
		if (had + kept >= FAVOURITES_MOST) {
			room = false;
			continue;
		}
		Settings colors = *settings;
		const uint32_t *changing = changing_colors(&colors, seeds[i]);
		Favourite one = {.seed = seeds[i], .has_colors = changing != NULL};
		if (changing) memcpy(one.colors, changing, sizeof one.colors);
		now[kept++] = one; /* the newest first */
	}
	changed = kept;
	for (int i = 0; i < had; i++) {
		bool gone = false;
		for (int k = 0; !on && k < count; k++) gone |= seeds_alike(was[i].seed, seeds[k]);
		if (gone) changed++;
		else if (room) now[kept++] = was[i];
	}
	int result = !room ? FAVOURITES_NO_ROOM : changed && !write_favourites(now, kept) ? 0 : changed;
	if (turn) {
		ReleaseMutex(turn);
		CloseHandle(turn);
	}
	return result;
}

/* Gives a favourite the colours it was kept with, if they're ones that change. */
static void favourite_colors(uint64_t seed, Settings *settings) {
	uint32_t *colors = changing_colors(settings, seed);
	if (!colors) return;
	Favourite list[FAVOURITES_MOST];
	int count = read_favourites(list);
	for (int i = 0; i < count; i++)
		if (list[i].seed == seed && list[i].has_colors)
			memcpy(colors, list[i].colors, sizeof list[i].colors);
}

uint64_t store_kinds_seen(void) {
	return (uint64_t)get_number(STATE, L"state", L"kinds-seen", (int64_t)ALL_KINDS);
}

void store_set_kinds_seen(uint64_t seen) { put_number(STATE, L"state", L"kinds-seen", (int64_t)seen); }

void store_note_kinds(void) {
	if (get_number(STATE, L"state", L"kinds-seen", 0)) return; /* -1 is all 64 */
	/* None is kept from before 1.3. Settings saved before 1.4 don't say how many kinds there were. */
	bool older = store_exists() && get_number(SETTINGS, MAIN, L"kinds-known", 0) == 0;
	store_set_kinds_seen(older ? ((uint64_t)1 << V13_KIND_COUNT) - 1 : ALL_KINDS);
}

#define SUIT_TRIES 24

/* One of some favourites, at random. If patterns are to go with Windows' light or dark mode, one that
 * does; false if none was found, and then it's the one that's nearest to it. */
static bool one_of(const Settings *settings, uint64_t *seeds, int count, uint64_t *seed) {
	double most = -10;
	for (int i = 0; i < count && i < SUIT_TRIES; i++) {
		int at = i + (int)(store_new_seed() % (uint32_t)(count - i));
		uint64_t tried = seeds[at], used;
		seeds[at] = seeds[i];
		seeds[i] = tried;
		if (!settings->tone) {
			*seed = tried;
			return true;
		}
		Pattern pattern = store_pick(settings, tried, &used);
		double suits = pattern_suits(&pattern, settings->look.size, 1920, 1080,
			settings_wants_dark(settings, settings->dark_now));
		if (suits <= most) continue;
		most = suits;
		*seed = tried;
		if (suits >= 1) return true;
	}
	return false;
}

bool store_bring_back(const Settings *settings, const uint64_t *others, int count, const uint64_t *last, uint64_t *seed) {
	uint64_t favourites[FAVOURITES_MOST], fresh[FAVOURITES_MOST], older[FAVOURITES_MOST];
	int all = store_favourites(favourites), fresh_count = 0, older_count = 0;
	if (!all || (int)(store_new_seed() % 100) >= FAVOURITES_PERCENT[settings->favourites]) return false;
	for (int i = 0; i < all; i++) {
		bool seen = false;
		for (int k = 0; k < count; k++) seen |= seeds_alike(others[k], favourites[i]);
		if (!seen) fresh[fresh_count++] = favourites[i];
		if (!last || !seeds_alike(favourites[i], *last)) older[older_count++] = favourites[i];
	}
	if (one_of(settings, fresh, fresh_count, seed) || one_of(settings, older, older_count, seed)) return true;
	if (settings->favourites != FAVOURITES_ONLY) return false;
	/* There's just the one, or none that goes with how Windows is. */
	if (!fresh_count && !older_count) *seed = favourites[0];
	return true;
}

bool store_is_favourite(uint64_t seed) {
	uint64_t seeds[FAVOURITES_MOST];
	int count = store_favourites(seeds);
	for (int i = 0; i < count; i++)
		if (seeds_alike(seeds[i], seed)) return true;
	return false;
}

#define LINKS_KEPT 20 /* the patterns of the last links opened; favourites are kept too */

static bool link_path(uint32_t number, wchar_t path[PATH_ROOM]) {
	wchar_t name[32];
	_snwprintf(name, ARRAYSIZE(name), L"link-%lu.txt", (unsigned long)number);
	return store_path(name, path);
}

/* Whether a favourite or what a monitor shows or has shown is a link's pattern. */
static bool is_link_used(uint32_t number) {
	wchar_t path[PATH_ROOM], all[MONITORS_ROOM];
	if (store_is_favourite(seed_link(number)) || !store_path(STATE, path)) return true;
	GetPrivateProfileSectionW(MONITORS, all, ARRAYSIZE(all), path);
	for (const wchar_t *line = all; *line; line += wcslen(line) + 1) {
		const wchar_t *value = wcschr(line, L'=');
		uint64_t seeds[SEEDS_MOST];
		int count = value ? seeds_of(value + 1, seeds) : 0;
		for (int i = 0; i < count; i++)
			if (seeds[i] == seed_link(number)) return true;
	}
	return false;
}

/* Deletes the patterns of older links that nothing needs any more. */
static void tidy_links(uint32_t newest) {
	wchar_t pattern[PATH_ROOM], path[PATH_ROOM];
	WIN32_FIND_DATAW found;
	if (!store_path(L"link-*.txt", pattern)) return;
	HANDLE search = FindFirstFileW(pattern, &found);
	if (search == INVALID_HANDLE_VALUE) return;
	do {
		uint32_t number = (uint32_t)wcstoul(&found.cFileName[5], NULL, 10);
		if (number && number + LINKS_KEPT <= newest && !is_link_used(number) && link_path(number, path)) DeleteFileW(path);
	} while (FindNextFileW(search, &found));
	FindClose(search);
}

bool store_add_link(const char *link, uint64_t *seed) {
	Pattern unused;
	size_t length = strlen(link);
	if (!link_read(link, &unused)) return false;
	uint32_t number = (uint32_t)get_number(STATE, L"state", L"links", 0);
	wchar_t path[PATH_ROOM];
	HANDLE file = INVALID_HANDLE_VALUE;
	/* Another process may be adding one too: a number that's taken isn't used again. */
	for (int tries = 0; tries < 50 && file == INVALID_HANDLE_VALUE; tries++) {
		if (!link_path(++number, path)) return false;
		file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
		if (file == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) return false;
	}
	if (file == INVALID_HANDLE_VALUE) return false;
	DWORD written;
	bool done = WriteFile(file, link, (DWORD)length, &written, NULL) && written == length;
	CloseHandle(file);
	if (!done || !put_number(STATE, L"state", L"links", number)) {
		DeleteFileW(path);
		return false;
	}
	*seed = seed_link(number);
	tidy_links(number);
	return true;
}

static bool link_pattern(uint64_t seed, Pattern *pattern) {
	wchar_t path[PATH_ROOM];
	if (!link_path((uint32_t)seed, path)) return false;
	HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE) return false;
	static char link[LINK_TEXT_MOST + 1];
	DWORD length = 0;
	bool read = ReadFile(file, link, LINK_TEXT_MOST, &length, NULL);
	CloseHandle(file);
	link[length] = 0;
	return read && link_read(link, pattern);
}

Pattern store_pick(const Settings *settings, uint64_t seed, uint64_t *used) {
	Pattern pattern;
	if (!seed_is_link(seed)) {
		Settings own = *settings;
		favourite_colors(seed, &own);
		return settings_pick(&own, seed, used);
	}
	if (link_pattern(seed, &pattern)) {
		*used = seed;
		return pattern;
	}
	/* Its file has gone: something in its place. */
	return settings_pick(settings, (uint32_t)seed, used);
}

/* By version, as another may have other settings, and by the process that shares them. */
static void name_shared(DWORD process, wchar_t name[64]) {
	_snwprintf(name, 64, L"Local\\SkifteChoices-" APP_VERSION L"-%lu", (unsigned long)process);
	name[63] = 0;
}

bool store_share(const Settings *settings) {
	static HANDLE shared; /* until the process ends */
	if (!shared) {
		wchar_t name[64];
		name_shared(GetCurrentProcessId(), name);
		HANDLE made = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof *settings, name);
		if (made && GetLastError() == ERROR_ALREADY_EXISTS) {
			/* Another program's. */
			CloseHandle(made);
			made = NULL;
		}
		shared = made;
	}
	Settings *view = shared ? MapViewOfFile(shared, FILE_MAP_WRITE, 0, 0, sizeof *view) : NULL;
	if (!view) return false;
	*view = *settings;
	UnmapViewOfFile(view);
	return true;
}

static DWORD shared_by;

void store_use_shared(unsigned long process) { shared_by = process; }

/* Any program of the user's can write there: a bool may be neither true nor false. */
static void fix_bool(bool *value) {
	unsigned char byte;
	memcpy(&byte, value, 1);
	*value = byte != 0;
}

Settings store_shared(void) {
	Settings settings = store_load();
	if (!shared_by) return settings;
	wchar_t name[64];
	name_shared(shared_by, name);
	HANDLE shared = OpenFileMappingW(FILE_MAP_READ, FALSE, name);
	const void *view = shared ? MapViewOfFile(shared, FILE_MAP_READ, 0, 0, sizeof settings) : NULL;
	if (view) {
		memcpy(&settings, view, sizeof settings);
		UnmapViewOfFile(view);
		bool *bools[] = {&settings.made_up, &settings.accent, &settings.one_for_all, &settings.paused, &settings.span,
			&settings.night_dims, &settings.updates, &settings.dark_now, &settings.all_desktops,
			&settings.saver_span, &settings.its_own};
		for (int i = 0; i < (int)ARRAYSIZE(bools); i++) fix_bool(bools[i]);
		settings_fix(&settings);
	}
	if (shared) CloseHandle(shared);
	return settings;
}

/* RtlGenRandom, by the name advapi32 has it under. That passes it on to another library, which Windows
 * would look for beside this program if it were asked for before wWinMain. */
static bool random_bytes(void *buffer, ULONG length) {
	BOOLEAN(NTAPI *fill)(void *, ULONG) =
		(void *)GetProcAddress(GetModuleHandleW(L"advapi32.dll"), "SystemFunction036");
	return fill && fill(buffer, length);
}

uint64_t store_new_seed(void) {
	uint32_t seed;
	if (!random_bytes(&seed, sizeof seed)) seed = GetTickCount() * 2654435761u;
	return seed;
}
