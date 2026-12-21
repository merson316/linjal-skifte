#include "update.h"

#include <stdio.h>
#include <string.h>

#include "app.h"

#include <shellapi.h>

#include "fetch.h"
#include "store.h"

static const wchar_t STATE[] = L"state", FOUND[] = L"update", LOOKED[] = L"update-looked";

static void found_before(char version[VERSION_ROOM]) {
	wchar_t text[PATH_ROOM];
	int i = 0;
	store_get(STATE, FOUND, text);
	for (; text[i] && i < VERSION_ROOM - 1; i++) version[i] = text[i] < 128 ? (char)text[i] : '?';
	version[i] = 0;
}

bool update_known(char version[VERSION_ROOM]) {
	found_before(version);
	return version_is_newer(version, APP_VERSION) && store_load().updates;
}

static void set_looked(int64_t when) {
	wchar_t text[32];
	_snwprintf(text, ARRAYSIZE(text), L"%I64d", (long long)when);
	store_set(STATE, LOOKED, text);
}

bool update_due(int64_t now) {
	wchar_t text[PATH_ROOM];
	store_get(STATE, LOOKED, text);
	if (!*text) { /* the first time: it has only just been downloaded */
		set_looked(now);
		return false;
	}
	if (!version_check_due(_wcstoi64(text, NULL, 10), now)) return false;
	set_looked(version_check_failed(now));
	return true;
}

bool update_look(const char *than, bool *fresh) {
	char version[VERSION_ROOM], before[VERSION_ROOM];
	*fresh = false;
	if (!fetch_latest_version(version)) return false;
	set_looked(store_now());
	found_before(before);
	*fresh = version_is_newer(version, than) && strcmp(version, before) != 0;
	wchar_t text[VERSION_ROOM];
	_snwprintf(text, ARRAYSIZE(text), L"%hs", version);
	return store_set(STATE, FOUND, text);
}

bool update_open_page(void) {
	return (INT_PTR)ShellExecuteW(NULL, L"open", L"https://github.com/merson316/linjal-skifte/releases/latest",
		NULL, NULL, SW_SHOWNORMAL) > 32;
}
