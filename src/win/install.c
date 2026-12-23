#include "install.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "lock.h"
#include "store.h"
#include "tray.h"

#include <shellapi.h>

static const wchar_t RUN[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t SCREENSAVERS[] = L"Control Panel\\Desktop";
static const wchar_t EARLIER[] = L"screensaver"; /* where state.ini keeps the one before */
static const wchar_t COPY[] = L"Skifte.scr";

static bool this_file(wchar_t path[PATH_ROOM]) {
	DWORD length = GetModuleFileNameW(NULL, path, PATH_ROOM);
	return length > 0 && length < PATH_ROOM;
}

static bool read_value(const wchar_t *key, const wchar_t *name, wchar_t value[PATH_ROOM]) {
	DWORD size = PATH_ROOM * sizeof(wchar_t);
	value[0] = 0;
	return RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, NULL, value, &size) ==
		ERROR_SUCCESS;
}

static bool write_value(const wchar_t *key, const wchar_t *name, const wchar_t *value) {
	return RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, value,
		(DWORD)((wcslen(value) + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

bool install_is_screensaver_file(void) {
	wchar_t path[PATH_ROOM];
	if (!this_file(path)) return false;
	size_t length = wcslen(path);
	return length > 4 && lstrcmpiW(&path[length - 4], L".scr") == 0;
}

bool install_is_temporary(void) {
	wchar_t path[PATH_ROOM], folder[PATH_ROOM], x[PATH_ROOM], y[PATH_ROOM];
	DWORD length = GetTempPathW(PATH_ROOM, folder);
	if (!this_file(path) || length == 0 || length >= PATH_ROOM) return false;
	/* Either may be in the short form, as in LONGNA~1. */
	DWORD m = GetLongPathNameW(path, x, PATH_ROOM), n = GetLongPathNameW(folder, y, PATH_ROOM);
	if (m == 0 || m >= PATH_ROOM || n == 0 || n >= PATH_ROOM) return false;
	return _wcsnicmp(x, y, wcslen(y)) == 0;
}

/* Task Manager's own switch: Windows keeps what it turned off here, with an odd first byte. */
static const wchar_t APPROVED[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";

static bool is_turned_off(void) {
	BYTE state[64] = {0};
	DWORD size = sizeof state;
	return RegGetValueW(HKEY_CURRENT_USER, APPROVED, APP_NAME, RRF_RT_REG_BINARY, NULL, state, &size) == ERROR_SUCCESS &&
		size > 0 && state[0] & 1;
}

bool install_startup_get(void) {
	wchar_t value[PATH_ROOM];
	return read_value(RUN, APP_NAME, value) && !is_turned_off();
}

bool install_startup_set(bool on) {
	if (!on) {
		LSTATUS status = RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, APP_NAME);
		return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
	}
	wchar_t path[PATH_ROOM], line[PATH_ROOM + 32];
	if (install_is_screensaver_file() || install_is_temporary() || !this_file(path)) return false;
	_snwprintf(line, ARRAYSIZE(line), L"\"%ls\" " AT_SIGN_IN, path);
	if (is_turned_off()) RegDeleteKeyValueW(HKEY_CURRENT_USER, APPROVED, APP_NAME);
	return write_value(RUN, APP_NAME, line);
}

/* Whether two paths are one. Windows may write them in the short form, as in LONGNA~1. */
bool install_is_same_path(const wchar_t *a, const wchar_t *b) {
	wchar_t x[PATH_ROOM], y[PATH_ROOM];
	DWORD m = GetLongPathNameW(a, x, PATH_ROOM), n = GetLongPathNameW(b, y, PATH_ROOM);
	bool both = m > 0 && m < PATH_ROOM && n > 0 && n < PATH_ROOM;
	return lstrcmpiW(both ? x : a, both ? y : b) == 0;
}

static bool exists(const wchar_t *path) { return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES; }

/* A copy keeps the time its original was written, so the same time and size is the same file. */
static bool is_same_file(const wchar_t *a, const wchar_t *b) {
	WIN32_FILE_ATTRIBUTE_DATA x, y;
	return GetFileAttributesExW(a, GetFileExInfoStandard, &x) &&
		GetFileAttributesExW(b, GetFileExInfoStandard, &y) && x.nFileSizeLow == y.nFileSizeLow &&
		CompareFileTime(&x.ftLastWriteTime, &y.ftLastWriteTime) == 0;
}

bool install_saver_path(wchar_t *path, int room) {
	wchar_t folder[MAX_PATH];
	UINT length = GetSystemDirectoryW(folder, MAX_PATH);
	if (length == 0 || length >= MAX_PATH) return false;
	int written = _snwprintf(path, (size_t)room, L"%ls\\%ls", folder, COPY);
	return written > 0 && written < room;
}

bool install_saver_file(bool there) {
	wchar_t path[PATH_ROOM], copy[PATH_ROOM];
	if (!this_file(path) || !install_saver_path(copy, PATH_ROOM)) return false;
	if (there ? CopyFileW(path, copy, FALSE) : DeleteFileW(copy) || !exists(copy)) return true;
	/* It may be running, in the preview of Windows' own dialog: then it can be moved out of the way, to
	 * go when Windows next starts. */
	wchar_t old[PATH_ROOM + 8];
	_snwprintf(old, ARRAYSIZE(old), L"%ls.old", copy);
	if (!MoveFileExW(copy, old, MOVEFILE_REPLACE_EXISTING)) return false;
	MoveFileExW(old, NULL, MOVEFILE_DELAY_UNTIL_REBOOT);
	return !there || CopyFileW(path, copy, FALSE);
}

/* Does install_saver_file in a process of its own that Windows asks the user to approve. */
static bool ask_for_saver_file(bool there) {
	wchar_t path[PATH_ROOM], folder[MAX_PATH];
	if (!this_file(path) || !GetSystemDirectoryW(folder, MAX_PATH)) return false;
	SHELLEXECUTEINFOW start = {.cbSize = sizeof start,
		.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI,
		.hwnd = GetActiveWindow(), .lpVerb = L"runas", .lpFile = path,
		.lpParameters = there ? L"--saver-file on" : L"--saver-file off", .lpDirectory = folder,
		.nShow = SW_HIDE};
	if (!ShellExecuteExW(&start) || !start.hProcess) return false;
	DWORD code = EXIT_FAILED;
	WaitForSingleObject(start.hProcess, INFINITE);
	GetExitCodeProcess(start.hProcess, &code);
	CloseHandle(start.hProcess);
	return code == EXIT_DONE;
}

bool install_saver_is_old(void) {
	wchar_t path[PATH_ROOM], copy[PATH_ROOM];
	return !install_is_screensaver_file() && this_file(path) &&
		install_saver_path(copy, PATH_ROOM) && exists(copy) && !is_same_file(path, copy);
}

bool install_saver_get(void) {
	wchar_t chosen[PATH_ROOM], copy[PATH_ROOM];
	return read_value(SCREENSAVERS, L"SCRNSAVE.EXE", chosen) && install_saver_path(copy, PATH_ROOM) &&
		install_is_same_path(chosen, copy);
}

/* Keeps which screensaver is chosen, how long it waits and whether it's on. */
static bool keep_screensaver(void) {
	wchar_t path[PATH_ROOM], number[16];
	UINT wait = 0;
	BOOL active = FALSE;
	read_value(SCREENSAVERS, L"SCRNSAVE.EXE", path);
	SystemParametersInfoW(SPI_GETSCREENSAVETIMEOUT, 0, &wait, 0);
	SystemParametersInfoW(SPI_GETSCREENSAVEACTIVE, 0, &active, 0);
	_snwprintf(number, ARRAYSIZE(number), L"%u", wait);
	return store_set(EARLIER, L"path", path) && store_set(EARLIER, L"wait", number) &&
		store_set(EARLIER, L"active", active ? L"1" : L"0");
}

static bool put_back_screensaver(void) {
	wchar_t path[PATH_ROOM], wait[PATH_ROOM], active[PATH_ROOM];
	store_get(EARLIER, L"path", path);
	store_get(EARLIER, L"wait", wait);
	store_get(EARLIER, L"active", active);
	if (*path) {
		if (!write_value(SCREENSAVERS, L"SCRNSAVE.EXE", path)) return false;
	} else if (RegDeleteKeyValueW(HKEY_CURRENT_USER, SCREENSAVERS, L"SCRNSAVE.EXE")) {
		return false;
	}
	/* Only a wait that Skifte had to choose is undone; another may be the user's since. */
	if (*wait && wcstoul(wait, NULL, 10) == 0)
		SystemParametersInfoW(SPI_SETSCREENSAVETIMEOUT, 0, NULL, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
	SystemParametersInfoW(SPI_SETSCREENSAVEACTIVE, *active == L'1', NULL,
		SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
	return true;
}

bool install_saver_set(bool on) {
	wchar_t copy[PATH_ROOM];
	if (!install_saver_path(copy, PATH_ROOM)) return false;
	if (!on) {
		if (install_saver_get() && !put_back_screensaver()) return false;
		if (exists(copy)) ask_for_saver_file(false);
		return true;
	}
	if ((!exists(copy) || install_saver_is_old()) && !ask_for_saver_file(true)) return false;
	if (install_saver_get()) return true;
	if (!keep_screensaver() || !write_value(SCREENSAVERS, L"SCRNSAVE.EXE", copy)) return false;
	UINT wait = 0;
	SystemParametersInfoW(SPI_GETSCREENSAVETIMEOUT, 0, &wait, 0);
	if (wait == 0)
		SystemParametersInfoW(SPI_SETSCREENSAVETIMEOUT, 600, NULL, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
	return SystemParametersInfoW(SPI_SETSCREENSAVEACTIVE, TRUE, NULL,
		SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
}

void install_refresh(void) {
	wchar_t chosen[PATH_ROOM], copy[PATH_ROOM];
	if (install_startup_get()) install_startup_set(true);
	if (!store_path(COPY, copy)) return;
	if (read_value(SCREENSAVERS, L"SCRNSAVE.EXE", chosen) && install_is_same_path(chosen, copy))
		put_back_screensaver();
	DeleteFileW(copy);
}

static void end_tray(void) {
	for (int i = 0; i < 120; i++) {
		HWND window = FindWindowW(TRAY_CLASS, NULL);
		if (!window) return;
		if (i == 0) PostMessageW(window, TRAY_QUIT, 0, 0);
		Sleep(100);
	}
}

enum Restore install_remove(enum Restore *lock_screen) {
	end_tray();
	enum Restore restored = desktop_restore();
	if (restored == RESTORE_FAILED) return restored; /* what's kept is still needed */
	/* Or one that's being drawn now would come after. */
	Settings settings = store_load();
	settings.lock_screen = false;
	store_save(&settings);
	*lock_screen = lock_restore();
	if (*lock_screen == RESTORE_FAILED) lock_keep_picture();
	install_startup_set(false);
	install_saver_set(false);
	desktop_forget();
	const wchar_t *const files[] = {L"settings.ini", L"state.ini", COPY, L"lock-before.img", L"lock.png", L"favourites.txt", L"favourites.new"};
	wchar_t path[PATH_ROOM];
	for (int i = 0; i < (int)ARRAYSIZE(files); i++)
		if (store_path(files[i], path)) store_delete(path);
	/* The folder goes only if there's nothing left in it. */
	if (store_path(L"", path)) {
		path[wcslen(path) - 1] = 0;
		RemoveDirectoryW(path);
	}
	return restored;
}
