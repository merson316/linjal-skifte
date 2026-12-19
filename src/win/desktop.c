#define COBJMACROS
#include "desktop.h"

#include <initguid.h>

#include "com.h"

#include <shellapi.h>
#include <shobjidl.h>

#include <stdio.h>
#include <stdlib.h>

#include "core/raster.h"
#include "png.h"
#include "store.h"

static const wchar_t BEFORE[] = L"before"; /* where state.ini keeps what Remove puts back */
static const wchar_t SCREENSAVERS[] = L"Control Panel\\Desktop";
#define MOST_MONITORS 32

static IDesktopWallpaper *open_desktop(void) {
	void *desktop;
	HRESULT hr = com_create(&CLSID_DesktopWallpaper, &IID_IDesktopWallpaper, &desktop);
	return SUCCEEDED(hr) ? desktop : NULL;
}

/* The names of every monitor Windows remembers, plugged in or not. Free each with com_free. */
static int monitors_of(IDesktopWallpaper *desktop, wchar_t *names[MOST_MONITORS]) {
	UINT count = 0;
	int n = 0;
	if (FAILED(IDesktopWallpaper_GetMonitorDevicePathCount(desktop, &count))) return 0;
	for (UINT i = 0; i < count && n < MOST_MONITORS; i++)
		if (SUCCEEDED(IDesktopWallpaper_GetMonitorDevicePathAt(desktop, i, &names[n])) && names[n]) n++;
	return n;
}

static bool is_file(const wchar_t *path) {
	DWORD what = GetFileAttributesW(path);
	return what != INVALID_FILE_ATTRIBUTES && !(what & FILE_ATTRIBUTE_DIRECTORY);
}

/* One process at a time changes the wallpaper, or each would take the other's pictures away. */
static HANDLE take_turn(void) {
	HANDLE turn = CreateMutexW(NULL, FALSE, L"Local\\SkifteRender");
	if (!turn) return NULL;
	DWORD waited = WaitForSingleObject(turn, 30000);
	if (waited == WAIT_OBJECT_0 || waited == WAIT_ABANDONED) return turn;
	CloseHandle(turn);
	return NULL;
}

static void end_turn(HANDLE turn) {
	ReleaseMutex(turn);
	CloseHandle(turn);
}

/* --- Before Skifte --- */

/* What fills the background, as Windows' settings keep it. */
enum { BG_PICTURE, BG_COLOR, BG_SLIDESHOW, BG_SPOTLIGHT };

static int background_type(void) {
	DWORD type = BG_PICTURE, size = sizeof type;
	RegGetValueW(HKEY_CURRENT_USER,
		L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Wallpapers", L"BackgroundType",
		RRF_RT_REG_DWORD, NULL, &type, &size);
	return (int)type;
}

static bool keep_number(const wchar_t *name, unsigned long value) {
	wchar_t text[32];
	_snwprintf(text, ARRAYSIZE(text), L"%lu", value);
	return store_set(BEFORE, name, text);
}

static unsigned long kept_number(const wchar_t *name) {
	wchar_t text[PATH_ROOM];
	store_get(BEFORE, name, text);
	return wcstoul(text, NULL, 10);
}

static void numbered(wchar_t name[32], const wchar_t *what, int i) {
	_snwprintf(name, 32, L"%ls%d", what, i);
}

static void keep_screensaver(const wchar_t *name) {
	wchar_t value[PATH_ROOM] = L"";
	DWORD size = sizeof value;
	RegGetValueW(HKEY_CURRENT_USER, SCREENSAVERS, name, RRF_RT_REG_SZ, NULL, value, &size);
	store_set(BEFORE, name, value);
}

/* The folder a slideshow takes its pictures from. */
static void keep_slideshow(IDesktopWallpaper *desktop) {
	IShellItemArray *items = NULL;
	IShellItem *item = NULL;
	wchar_t *path = NULL;
	if (SUCCEEDED(IDesktopWallpaper_GetSlideshow(desktop, &items)) && items &&
		SUCCEEDED(IShellItemArray_GetItemAt(items, 0, &item)) &&
		SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path))) {
		store_set(BEFORE, L"slideshow", path);
		com_free(path);
	}
	if (item) IShellItem_Release(item);
	if (items) IShellItemArray_Release(items);
	DESKTOP_SLIDESHOW_OPTIONS options;
	UINT tick;
	if (SUCCEEDED(IDesktopWallpaper_GetSlideshowOptions(desktop, &options, &tick))) {
		keep_number(L"slideshow-options", options);
		keep_number(L"slideshow-tick", tick);
	}
}

bool desktop_backup(void) {
	if (kept_number(L"kept")) return true;
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return false;
	int type = background_type();
	bool kept = keep_number(L"type", (unsigned long)type);
	DESKTOP_WALLPAPER_POSITION position = DWPOS_FILL;
	COLORREF color = 0;
	IDesktopWallpaper_GetPosition(desktop, &position);
	IDesktopWallpaper_GetBackgroundColor(desktop, &color);
	keep_number(L"position", position);
	keep_number(L"color", color);
	if (type == BG_SLIDESHOW) keep_slideshow(desktop);
	wchar_t *monitors[MOST_MONITORS];
	int count = monitors_of(desktop, monitors);
	for (int i = 0; i < count; i++) {
		wchar_t name[32], copy[PATH_ROOM], *path = NULL;
		if (SUCCEEDED(IDesktopWallpaper_GetWallpaper(desktop, monitors[i], &path)) && path && *path) {
			numbered(name, L"monitor", i);
			store_set(BEFORE, name, monitors[i]);
			numbered(name, L"picture", i);
			store_set(BEFORE, name, path);
			/* The file may be one that Windows writes over, so a copy is kept too. */
			const wchar_t *dot = wcsrchr(path, L'.');
			wchar_t file[64];
			_snwprintf(file, ARRAYSIZE(file), L"before-%d%ls", i,
				dot && wcslen(dot) < 8 && !wcschr(dot, L'\\') ? dot : L".jpg");
			if (store_path(file, copy) && CopyFileW(path, copy, FALSE)) {
				numbered(name, L"copy", i);
				store_set(BEFORE, name, copy);
			}
		}
		com_free(path);
		com_free(monitors[i]);
	}
	IDesktopWallpaper_Release(desktop);
	keep_screensaver(L"SCRNSAVE.EXE");
	keep_screensaver(L"ScreenSaveActive");
	return kept && keep_number(L"monitors", (unsigned long)count) && keep_number(L"kept", 1);
}

static bool start_slideshow(IDesktopWallpaper *desktop, const wchar_t *folder) {
	IShellItem *item = NULL;
	IShellItemArray *items = NULL;
	HRESULT hr = SHCreateItemFromParsingName(folder, NULL, &IID_IShellItem, (void **)&item);
	if (SUCCEEDED(hr))
		hr = SHCreateShellItemArrayFromShellItem(item, &IID_IShellItemArray, (void **)&items);
	if (SUCCEEDED(hr)) hr = IDesktopWallpaper_SetSlideshow(desktop, items);
	if (SUCCEEDED(hr))
		IDesktopWallpaper_SetSlideshowOptions(desktop,
			(DESKTOP_SLIDESHOW_OPTIONS)kept_number(L"slideshow-options"),
			kept_number(L"slideshow-tick"));
	if (items) IShellItemArray_Release(items);
	if (item) IShellItem_Release(item);
	return SUCCEEDED(hr);
}

/* Puts each monitor's picture back. True if there was one and none failed. */
static bool put_back_pictures(IDesktopWallpaper *desktop) {
	int count = (int)kept_number(L"monitors"), done = 0;
	bool failed = false;
	for (int i = 0; i < count && i < MOST_MONITORS; i++) {
		wchar_t name[32], monitor[PATH_ROOM], path[PATH_ROOM];
		numbered(name, L"monitor", i);
		store_get(BEFORE, name, monitor);
		if (!*monitor) continue;
		numbered(name, L"picture", i);
		store_get(BEFORE, name, path);
		/* Windows writes the picture it shows to its own files, so those are ours by now. */
		if (!is_file(path) || wcsstr(path, L"\\Microsoft\\Windows\\Themes\\")) {
			numbered(name, L"copy", i);
			store_get(BEFORE, name, path);
		}
		RECT place;
		bool here = IDesktopWallpaper_GetMonitorRECT(desktop, monitor, &place) == S_OK;
		if (is_file(path) && SUCCEEDED(IDesktopWallpaper_SetWallpaper(desktop, monitor, path))) done++;
		else if (here) failed = true; /* one that's unplugged can't be set, and needn't be */
	}
	return done > 0 && !failed;
}

static enum Restore put_back(void) {
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return RESTORE_FAILED;
	unsigned long type = kept_number(L"type");
	IDesktopWallpaper_SetBackgroundColor(desktop, kept_number(L"color"));
	bool done;
	if (type == BG_COLOR) {
		done = SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, (void *)L"",
			SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
	} else {
		done = put_back_pictures(desktop);
		wchar_t folder[PATH_ROOM];
		store_get(BEFORE, L"slideshow", folder);
		if (type == BG_SLIDESHOW && *folder) done = start_slideshow(desktop, folder);
	}
	IDesktopWallpaper_SetPosition(desktop, (DESKTOP_WALLPAPER_POSITION)kept_number(L"position"));
	IDesktopWallpaper_Release(desktop);
	if (!done) return RESTORE_FAILED;
	return type == BG_SPOTLIGHT ? RESTORED_NOT_SPOTLIGHT : RESTORED;
}

enum Restore desktop_restore(void) {
	if (!kept_number(L"kept")) return RESTORED; /* nothing was ever changed */
	HANDLE turn = take_turn();
	if (!turn) return RESTORE_FAILED;
	enum Restore restored = put_back();
	end_turn(turn);
	return restored;
}

bool desktop_put_back_screensaver(void) {
	wchar_t path[PATH_ROOM], active[PATH_ROOM];
	store_get(BEFORE, L"SCRNSAVE.EXE", path);
	store_get(BEFORE, L"ScreenSaveActive", active);
	HKEY key;
	if (RegOpenKeyExW(HKEY_CURRENT_USER, SCREENSAVERS, 0, KEY_SET_VALUE, &key)) return false;
	LSTATUS status;
	if (*path)
		status = RegSetValueExW(key, L"SCRNSAVE.EXE", 0, REG_SZ, (BYTE *)path,
			(DWORD)((wcslen(path) + 1) * sizeof(wchar_t)));
	else status = RegDeleteValueW(key, L"SCRNSAVE.EXE");
	RegCloseKey(key);
	SystemParametersInfoW(SPI_SETSCREENSAVEACTIVE, *path && *active != L'0', NULL,
		SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
	return status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
}

/* --- New wallpapers --- */

static bool draw_monitor(IDesktopWallpaper *desktop, const Settings *settings,
	const wchar_t *monitor, int number, bool same) {
	RECT place;
	if (IDesktopWallpaper_GetMonitorRECT(desktop, monitor, &place) != S_OK) return false;
	int w = place.right - place.left, h = place.bottom - place.top;
	if (w < 1 || h < 1 || w > RASTER_MOST || h > RASTER_MOST) return false;
	uint32_t seed;
	if (!same || !store_seed(monitor, &seed)) seed = store_new_seed();
	Pattern pattern = settings_pick(settings, seed, &seed);
	/* A new name each time: Windows may take a file it has shown before for the same picture. */
	wchar_t name[64], path[PATH_ROOM];
	_snwprintf(name, ARRAYSIZE(name), L"wall-%I64x-%d.png", (long long)store_now() << 16 |
		(GetTickCount() & 0xffff), number);
	uint8_t *pixels = malloc((size_t)w * h * 4);
	bool written = pixels && store_path(name, path) && draw_pattern(&pattern, w, h, pixels) &&
		png_write(path, pixels, w, h);
	free(pixels);
	if (!written) return false;
	/* Filled, or Windows would leave bars on a monitor that's turned while it's being set. */
	IDesktopWallpaper_SetPosition(desktop, DWPOS_FILL);
	if (FAILED(IDesktopWallpaper_SetWallpaper(desktop, monitor, path))) {
		DeleteFileW(path);
		return false;
	}
	store_set_seed(monitor, seed);
	return true;
}

/* Takes away those pictures that no monitor shows any more. */
static void tidy(IDesktopWallpaper *desktop, wchar_t **monitors, int count, const wchar_t *which) {
	wchar_t pattern[PATH_ROOM], path[PATH_ROOM];
	if (!store_path(which, pattern)) return;
	wchar_t *shown[MOST_MONITORS] = {0};
	bool known = true;
	for (int i = 0; i < count; i++)
		known &= SUCCEEDED(IDesktopWallpaper_GetWallpaper(desktop, monitors[i], &shown[i]));
	WIN32_FIND_DATAW found;
	HANDLE search = known ? FindFirstFileW(pattern, &found) : INVALID_HANDLE_VALUE;
	if (search != INVALID_HANDLE_VALUE) {
		do {
			bool used = !store_path(found.cFileName, path);
			for (int i = 0; i < count; i++) used |= shown[i] && lstrcmpiW(shown[i], path) == 0;
			if (!used) DeleteFileW(path);
		} while (FindNextFileW(search, &found));
		FindClose(search);
	}
	for (int i = 0; i < count; i++) com_free(shown[i]);
}

void desktop_forget(void) {
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return;
	wchar_t *monitors[MOST_MONITORS];
	int count = monitors_of(desktop, monitors);
	tidy(desktop, monitors, count, L"wall-*.png");
	tidy(desktop, monitors, count, L"before-*");
	for (int i = 0; i < count; i++) com_free(monitors[i]);
	IDesktopWallpaper_Release(desktop);
}

bool desktop_render(bool same) {
	HANDLE turn = take_turn();
	if (!turn) return false;
	IDesktopWallpaper *desktop = open_desktop();
	bool any = false;
	if (desktop && desktop_backup()) {
		Settings settings = store_load();
		wchar_t *monitors[MOST_MONITORS];
		int count = monitors_of(desktop, monitors);
		for (int i = 0; i < count; i++) any |= draw_monitor(desktop, &settings, monitors[i], i, same);
		tidy(desktop, monitors, count, L"wall-*.png");
		for (int i = 0; i < count; i++) com_free(monitors[i]);
	}
	if (desktop) IDesktopWallpaper_Release(desktop);
	end_turn(turn);
	return any;
}

bool desktop_shows_ours(void) {
	IDesktopWallpaper *desktop = open_desktop();
	wchar_t *monitors[MOST_MONITORS], start[PATH_ROOM];
	if (!desktop || !store_path(L"wall-", start)) return false;
	int count = monitors_of(desktop, monitors), ours = 0, others = 0;
	for (int i = 0; i < count; i++) {
		RECT place;
		wchar_t *path = NULL;
		if (IDesktopWallpaper_GetMonitorRECT(desktop, monitors[i], &place) == S_OK) {
			bool ok = SUCCEEDED(IDesktopWallpaper_GetWallpaper(desktop, monitors[i], &path)) && path &&
				_wcsnicmp(path, start, wcslen(start)) == 0 && is_file(path);
			ok ? ours++ : others++;
		}
		com_free(path);
		com_free(monitors[i]);
	}
	IDesktopWallpaper_Release(desktop);
	return ours > 0 && others == 0;
}

bool desktop_is_busy(void) {
	QUERY_USER_NOTIFICATION_STATE state;
	if (FAILED(SHQueryUserNotificationState(&state))) return false;
	return state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN ||
		state == QUNS_PRESENTATION_MODE;
}
