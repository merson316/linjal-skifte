#include "store.h"

#include <stdio.h>
#include <stdlib.h>

#include "app.h"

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

bool store_exists(void) {
	wchar_t path[PATH_ROOM];
	return store_path(SETTINGS, path) && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

Settings store_load(void) {
	Settings s = settings_default();
	s.wallpaper_minutes = (int)get_number(SETTINGS, MAIN, L"minutes", s.wallpaper_minutes);
	s.saver_seconds = (int)get_number(SETTINGS, MAIN, L"seconds", s.saver_seconds);
	s.kinds = (uint32_t)get_number(SETTINGS, MAIN, L"patterns", s.kinds);
	s.sets = (uint32_t)get_number(SETTINGS, MAIN, L"colours", s.sets);
	s.made_up = get_number(SETTINGS, MAIN, L"made-up", s.made_up) != 0;
	s.paused = get_number(SETTINGS, MAIN, L"paused", s.paused) != 0;
	settings_fix(&s);
	return s;
}

bool store_save(const Settings *s) {
	return put_number(SETTINGS, MAIN, L"minutes", s->wallpaper_minutes) &&
		put_number(SETTINGS, MAIN, L"seconds", s->saver_seconds) &&
		put_number(SETTINGS, MAIN, L"patterns", s->kinds) &&
		put_number(SETTINGS, MAIN, L"colours", s->sets) &&
		put_number(SETTINGS, MAIN, L"made-up", s->made_up) &&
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

bool store_seed(const wchar_t *monitor, uint32_t *seed) {
	wchar_t key[32];
	as_key(monitor, key);
	int64_t value = get_number(STATE, L"monitors", key, -1);
	*seed = (uint32_t)value;
	return value >= 0;
}

void store_set_seed(const wchar_t *monitor, uint32_t seed) {
	wchar_t key[32];
	as_key(monitor, key);
	put_number(STATE, L"monitors", key, seed);
}

/* RtlGenRandom, by the name advapi32 has it under. */
BOOLEAN NTAPI SystemFunction036(void *buffer, ULONG length);

uint32_t store_new_seed(void) {
	uint32_t seed;
	if (!SystemFunction036(&seed, sizeof seed)) seed = GetTickCount() * 2654435761u;
	return seed;
}
