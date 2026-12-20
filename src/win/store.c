#include "store.h"

#include <stdio.h>
#include <stdlib.h>

#include "app.h"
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

static bool put(const wchar_t *file, const wchar_t *section, const wchar_t *name,
	const wchar_t *value) {
	wchar_t path[PATH_ROOM];
	if (!store_path(file, path)) return false;
	mark_as_unicode(path);
	return WritePrivateProfileStringW(section, name, value, path);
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
static const wchar_t *const OWN[4] = {L"own-1", L"own-2", L"own-3", L"own-4"};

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
	uint32_t kinds = (uint32_t)get_number(SETTINGS, MAIN, L"patterns", (1 << OLD_KIND_COUNT) - 1);
	uint32_t sets = (uint32_t)get_number(SETTINGS, MAIN, L"colours", (1 << OLD_SET_COUNT) - 1);
	settings_from_old(&kinds, &sets);
	s.kinds = (uint32_t)get_number(SETTINGS, MAIN, L"kinds", kinds);
	s.sets = (uint32_t)get_number(SETTINGS, MAIN, L"sets", sets);
	s.made_up = get_number(SETTINGS, MAIN, L"made-up", s.made_up) != 0;
	s.own = get_number(SETTINGS, MAIN, L"own", s.own) != 0;
	for (int i = 0; i < 4; i++)
		s.own_colors[i] = (uint32_t)get_number(SETTINGS, MAIN, OWN[i], s.own_colors[i]);
	s.accent = get_number(SETTINGS, MAIN, L"accent", s.accent) != 0;
	ui_accent_shades(s.accent_colors);
	s.look.size = (int)get_number(SETTINGS, MAIN, L"size", s.look.size);
	s.look.brightness = (int)get_number(SETTINGS, MAIN, L"brightness", s.look.brightness);
	s.look.strength = (int)get_number(SETTINGS, MAIN, L"strength", s.look.strength);
	s.one_for_all = get_number(SETTINGS, MAIN, L"one-for-all", s.one_for_all) != 0;
	s.battery_waits = get_number(SETTINGS, MAIN, L"battery-waits", s.battery_waits) != 0;
	s.lock_screen = get_number(SETTINGS, MAIN, L"lock-screen", s.lock_screen) != 0;
	s.save_shape = (int)get_number(SETTINGS, MAIN, L"save-shape", s.save_shape);
	s.fade_ms = (int)get_number(SETTINGS, MAIN, L"fade", s.fade_ms);
	s.paused = get_number(SETTINGS, MAIN, L"paused", s.paused) != 0;
	settings_fix(&s);
	return s;
}

bool store_save(const Settings *s) {
	for (int i = 0; i < 4; i++)
		if (!put_number(SETTINGS, MAIN, OWN[i], s->own_colors[i])) return false;
	return put_number(SETTINGS, MAIN, L"minutes", s->wallpaper_minutes) &&
		put_number(SETTINGS, MAIN, L"seconds", s->saver_seconds) &&
		put_number(SETTINGS, MAIN, L"kinds", s->kinds) &&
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
		put_number(SETTINGS, MAIN, L"paused", s->paused);
}

int64_t store_now(void) {
	FILETIME time;
	GetSystemTimeAsFileTime(&time);
	return (int64_t)(((uint64_t)time.dwHighDateTime << 32 | time.dwLowDateTime) / 10000000) -
		11644473600;
}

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
#define SEEDS_MOST 10

static int seeds_of(const wchar_t *text, uint64_t seeds[SEEDS_MOST]) {
	int count = 0;
	for (wchar_t *end; count < SEEDS_MOST; text = end) {
		uint64_t seed = _wcstoui64(text, &end, 10);
		if (end == text) break;
		seeds[count++] = seed_kept(seed);
	}
	return count;
}

static int get_seeds(const wchar_t *monitor, uint64_t seeds[SEEDS_MOST]) {
	wchar_t key[32], text[PATH_ROOM];
	as_key(monitor, key);
	get(STATE, MONITORS, key, text);
	return seeds_of(text, seeds);
}

static void put_seeds(const wchar_t *monitor, const uint64_t *seeds, int count) {
	wchar_t key[32], text[SEEDS_MOST * 22] = L"";
	as_key(monitor, key);
	for (int i = 0, at = 0; i < count; i++)
		at += _snwprintf(&text[at], ARRAYSIZE(text) - (size_t)at, i ? L" %I64u" : L"%I64u",
			(unsigned long long)seed_kept(seeds[i]));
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

void store_go_back(const wchar_t *monitor) {
	uint64_t seeds[SEEDS_MOST];
	int count = get_seeds(monitor, seeds);
	if (count > 1) put_seeds(monitor, &seeds[1], count - 1);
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

/* The most seeds that any monitor has, and the newest of its. */
static int most_seeds(uint64_t *newest) {
	wchar_t path[PATH_ROOM], all[4096];
	int most = 0;
	*newest = 0;
	if (!store_path(STATE, path)) return 0;
	GetPrivateProfileSectionW(MONITORS, all, ARRAYSIZE(all), path);
	for (const wchar_t *line = all; *line; line += wcslen(line) + 1) {
		const wchar_t *value = wcschr(line, L'=');
		uint64_t seeds[SEEDS_MOST];
		int count = value ? seeds_of(value + 1, seeds) : 0;
		if (count <= most) continue;
		most = count;
		*newest = seeds[0];
	}
	return most;
}

bool store_any_seed(uint64_t *seed) { return most_seeds(seed) > 0; }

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

/* RtlGenRandom, by the name advapi32 has it under. */
BOOLEAN NTAPI SystemFunction036(void *buffer, ULONG length);

uint64_t store_new_seed(void) {
	uint32_t seed;
	if (!SystemFunction036(&seed, sizeof seed)) seed = GetTickCount() * 2654435761u;
	return seed;
}
