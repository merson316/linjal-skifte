#define COBJMACROS
#include "desktop.h"

#include <initguid.h>

#include "com.h"

#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/link.h"
#include "core/raster.h"
#include "fetch.h"
#include "png.h"
#include "store.h"
#include "tray.h"
#include "core/worth.h"

static const wchar_t BEFORE[] = L"before"; /* where state.ini keeps what Remove puts back */
static const wchar_t FILES[] = L"files";   /* and the picture that each monitor was last given */
#define MOST_MONITORS 32
#define WHOLE_MOST (16384 * 8640) /* pixels of a picture across all monitors */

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

static bool is_attached(IDesktopWallpaper *desktop, const wchar_t *monitor) {
	RECT place;
	return IDesktopWallpaper_GetMonitorRECT(desktop, monitor, &place) == S_OK;
}

static bool is_file(const wchar_t *path) {
	DWORD what = GetFileAttributesW(path);
	return what != INVALID_FILE_ATTRIBUTES && !(what & FILE_ATTRIBUTE_DIRECTORY);
}

/* A copy that Windows makes of the picture it shows. */
static bool is_windows_own(const wchar_t *path) {
	return wcsstr(path, L"\\Microsoft\\Windows\\Themes\\") != NULL;
}

/* The pictures that the monitors show; "" for a plain colour. Programs can also set one for all
 * monitors with an older call, and then IDesktopWallpaper goes on giving the pictures from
 * before that. So a picture that only the older call knows of is taken for the newer one. That's
 * wrong for some seconds after IDesktopWallpaper was used, so this is only for the backup. */
static void pictures_of(IDesktopWallpaper *desktop, wchar_t **monitors, int count,
	wchar_t pictures[][PATH_ROOM]) {
	wchar_t one[PATH_ROOM] = L"";
	bool asked = SystemParametersInfoW(SPI_GETDESKWALLPAPER, PATH_ROOM, one, 0);
	bool known = false;
	for (int i = 0; i < count; i++) {
		wchar_t *path = NULL;
		pictures[i][0] = 0;
		if (SUCCEEDED(IDesktopWallpaper_GetWallpaper(desktop, monitors[i], &path)) && path)
			lstrcpynW(pictures[i], path, PATH_ROOM);
		com_free(path);
		known |= lstrcmpiW(pictures[i], one) == 0;
	}
	if (!asked || known || is_windows_own(one)) return;
	for (int i = 0; i < count; i++) lstrcpynW(pictures[i], one, PATH_ROOM);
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

/* The one monitor that this is for, by its key, if it isn't for all. */
static const wchar_t *only_on;

void desktop_only_on(const wchar_t *key) { only_on = key; }

static bool is_for(const wchar_t *monitor) {
	wchar_t key[SCREEN_KEY];
	if (!only_on) return true;
	store_key(monitor, key);
	return lstrcmpiW(key, only_on) == 0;
}

/* Whether a monitor shows a picture drawn here, and not one that the user has chosen since. */
static bool shows_ours(IDesktopWallpaper *desktop, const wchar_t *monitor) {
	wchar_t start[PATH_ROOM], *path = NULL;
	bool ours = store_path(L"wall-", start) &&
		SUCCEEDED(IDesktopWallpaper_GetWallpaper(desktop, monitor, &path)) && path &&
		_wcsnicmp(path, start, wcslen(start)) == 0;
	com_free(path);
	return ours;
}

/* --- Before Skifte --- */

/* What fills the background, as Windows' settings keep it. */
enum { BG_PICTURE, BG_SLIDESHOW = 2, BG_SPOTLIGHT };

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

/* Whether a monitor had a picture of Skifte's, and shows a file that the user has chosen since. */
static bool is_users_own(IDesktopWallpaper *desktop, const wchar_t *monitor) {
	uint64_t seed;
	wchar_t *path = NULL;
	bool own = store_seed(monitor, &seed) && !shows_ours(desktop, monitor) &&
		SUCCEEDED(IDesktopWallpaper_GetWallpaper(desktop, monitor, &path)) && path && is_file(path) && !is_windows_own(path);
	com_free(path);
	return own;
}

/* Whether that's so on every monitor there is now. */
static bool chosen_since(IDesktopWallpaper *desktop) {
	wchar_t *monitors[MOST_MONITORS];
	int count = monitors_of(desktop, monitors), attached = 0, chosen = 0;
	for (int i = 0; i < count; i++) {
		if (is_attached(desktop, monitors[i])) {
			attached++;
			chosen += is_users_own(desktop, monitors[i]);
		}
		com_free(monitors[i]);
	}
	return attached && chosen == attached;
}

bool desktop_backup(bool again) {
	bool kept_before = kept_number(L"kept") != 0;
	if (kept_before && !again) return true;
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return false;
	if (kept_before) {
		if (!chosen_since(desktop)) {
			IDesktopWallpaper_Release(desktop);
			return true;
		}
		store_set(BEFORE, NULL, NULL); /* all of it */
	}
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
	wchar_t(*pictures)[PATH_ROOM] = calloc(MOST_MONITORS, sizeof *pictures);
	if (pictures) pictures_of(desktop, monitors, count, pictures);
	else kept = false;
	for (int i = 0; i < count; i++) {
		wchar_t name[32], copy[PATH_ROOM], file[64];
		const wchar_t *path = pictures ? pictures[i] : L"";
		if (*path) {
			numbered(name, L"monitor", i);
			store_set(BEFORE, name, monitors[i]);
			numbered(name, L"picture", i);
			store_set(BEFORE, name, path);
			/* The file may be one that Windows writes over, so a copy is kept too. */
			const wchar_t *dot = wcsrchr(path, L'.');
			_snwprintf(file, ARRAYSIZE(file), L"before-%d%ls", i,
				dot && wcslen(dot) < 8 && !wcschr(dot, L'\\') ? dot : L".jpg");
			if (store_path(file, copy) && CopyFileW(path, copy, FALSE)) {
				numbered(name, L"copy", i);
				store_set(BEFORE, name, copy);
			}
		}
		com_free(monitors[i]);
	}
	IDesktopWallpaper_Release(desktop);
	free(pictures);
	/* With no monitors Windows wasn't ready to say, and there'd be nothing to put back. */
	return kept && count > 0 && keep_number(L"monitors", (unsigned long)count) && keep_number(L"kept", 1);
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

/* The picture that a kept monitor had, or our copy of it. False if both are gone. */
static bool kept_picture(int i, wchar_t path[PATH_ROOM]) {
	wchar_t name[32];
	numbered(name, L"picture", i);
	store_get(BEFORE, name, path);
	/* Windows writes the picture it shows to its own files, so those are ours by now. */
	if (is_file(path) && !is_windows_own(path)) return true;
	numbered(name, L"copy", i);
	store_get(BEFORE, name, path);
	return is_file(path);
}

/* The picture to put back on a monitor: its own, or the first there is if it had none. */
static bool picture_for(const wchar_t *monitor, int kept, wchar_t path[PATH_ROOM]) {
	wchar_t name[32], other[PATH_ROOM];
	for (int i = 0; i < kept; i++) {
		numbered(name, L"monitor", i);
		store_get(BEFORE, name, other);
		if (wcscmp(other, monitor) == 0 && kept_picture(i, path)) return true;
	}
	for (int i = 0; i < kept; i++)
		if (kept_picture(i, path)) return true;
	return false;
}

/* Puts the pictures back on the monitors that show ours. */
static bool put_back_pictures(IDesktopWallpaper *desktop) {
	int kept = (int)kept_number(L"monitors"), done = 0;
	bool failed = false;
	wchar_t *monitors[MOST_MONITORS], path[PATH_ROOM];
	int count = monitors_of(desktop, monitors);
	for (int i = 0; i < count; i++) {
		RECT place;
		if (IDesktopWallpaper_GetMonitorRECT(desktop, monitors[i], &place) == S_OK &&
			shows_ours(desktop, monitors[i])) {
			if (picture_for(monitors[i], kept, path) &&
				SUCCEEDED(IDesktopWallpaper_SetWallpaper(desktop, monitors[i], path))) done++;
			else failed = true;
		}
		com_free(monitors[i]);
	}
	return done > 0 && !failed;
}

/* Whether there was any picture when Skifte came, or only a colour. */
static bool had_picture(void) {
	wchar_t name[32], path[PATH_ROOM];
	for (int i = 0; i < (int)kept_number(L"monitors"); i++) {
		numbered(name, L"picture", i);
		store_get(BEFORE, name, path);
		if (*path) return true;
	}
	return false;
}

bool desktop_shows_ours(void) {
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return false;
	wchar_t *monitors[MOST_MONITORS];
	int count = monitors_of(desktop, monitors);
	bool ours = false;
	for (int i = 0; i < count; i++) {
		RECT place;
		ours |= IDesktopWallpaper_GetMonitorRECT(desktop, monitors[i], &place) == S_OK &&
			shows_ours(desktop, monitors[i]);
		com_free(monitors[i]);
	}
	IDesktopWallpaper_Release(desktop);
	return ours;
}

/* Leaves only the colour. Explorer may still be busy with the picture from before and write it again
 * a moment later, so this looks for a while whether it stays. */
static bool set_no_picture(void) {
	wchar_t now[PATH_ROOM] = L"";
	bool done = false;
	for (int looks = 0; looks < 8; looks++) {
		if (looks == 0 || *now)
			done = SystemParametersInfoW(SPI_SETDESKWALLPAPER, 0, (void *)L"", SPIF_UPDATEINIFILE | SPIF_SENDCHANGE);
		Sleep(250);
		if (!SystemParametersInfoW(SPI_GETDESKWALLPAPER, PATH_ROOM, now, 0)) return done;
	}
	return done && !*now;
}

static enum Restore put_back(void) {
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return RESTORE_FAILED;
	unsigned long type = kept_number(L"type");
	/* These first: Explorer may write the old picture again when it hears of them, over a plain
	 * colour set before. */
	IDesktopWallpaper_SetPosition(desktop, (DESKTOP_WALLPAPER_POSITION)kept_number(L"position"));
	IDesktopWallpaper_SetBackgroundColor(desktop, kept_number(L"color"));
	bool done;
	/* Not by the type, which Windows may only write some time after the change. */
	if (!had_picture()) {
		done = set_no_picture();
	} else {
		done = put_back_pictures(desktop);
		wchar_t folder[PATH_ROOM];
		store_get(BEFORE, L"slideshow", folder);
		if (type == BG_SLIDESHOW && *folder && start_slideshow(desktop, folder)) done = true;
	}
	IDesktopWallpaper_Release(desktop);
	if (!done) return RESTORE_FAILED;
	return type == BG_SPOTLIGHT ? RESTORED_NOT_SPOTLIGHT : RESTORED;
}

enum Restore desktop_restore(void) {
	if (!kept_number(L"kept")) return RESTORED; /* nothing was ever changed */
	HANDLE turn = take_turn();
	if (!turn) return RESTORE_FAILED;
	enum Restore restored = desktop_shows_ours() ? put_back() : RESTORED;
	end_turn(turn);
	return restored;
}

/* --- New wallpapers --- */

/* One picture across all the monitors, drawn once, for each to take its part of. */
typedef struct {
	uint8_t *pixels;
	RECT box;
	Pattern pattern;
	uint64_t seed;
} Whole;

/* How patterns look now: dimmer at night, if that's wanted. */
static Look look_now(const Settings *settings) {
	SYSTEMTIME now;
	GetLocalTime(&now);
	return look_at(settings, now.wHour * 60 + now.wMinute);
}

/* Has a monitor's newest seed give what it gives now, whatever is chosen later. */
static void keep_exact(const Settings *settings, const wchar_t *monitor, uint64_t seed) {
	uint64_t used;
	if (seed_is_link(seed)) return;
	int set = store_pick(settings, seed, &used).set;
	store_replace_seed(monitor, seed_exact(used, set));
}

static bool draw_monitor(IDesktopWallpaper *desktop, const Settings *settings,
	const wchar_t *monitor, int number, enum Render what, uint64_t given, bool for_all, const Whole *whole) {
	RECT place;
	if (IDesktopWallpaper_GetMonitorRECT(desktop, monitor, &place) != S_OK) return false;
	int w = place.right - place.left, h = place.bottom - place.top;
	if (w < 1 || h < 1 || w > RASTER_MOST || h > RASTER_MOST) return false;
	uint64_t seed;
	bool drawn = store_seed(monitor, &seed);
	uint64_t before = seed;
	if (what == RENDER_SAME && drawn && !shows_ours(desktop, monitor)) return false;
	if (what == RENDER_PREVIOUS && !for_all && !store_seed_before(monitor, &seed)) return false;
	if (what == RENDER_NEXT || !drawn || for_all) seed = given;
	Look look = look_now(settings);
	Pattern pattern = whole ? whole->pattern : store_pick(settings, seed, &seed);
	if (!whole) look_colors(&pattern, &look);
	if (whole) seed = whole->seed;
	/* A new name each time: Windows may take a file it has shown before for the same picture. */
	wchar_t name[64], path[PATH_ROOM];
	_snwprintf(name, ARRAYSIZE(name), L"wall-%I64x-%d.png", (long long)store_now() << 16 |
		(GetTickCount() & 0xffff), number);
	uint8_t *pixels = malloc((size_t)w * h * 4);
	bool cut = false;
	if (pixels && whole) {
		int bw = whole->box.right - whole->box.left, x = place.left - whole->box.left, y = place.top - whole->box.top;
		for (int row = 0; row < h; row++)
			memcpy(&pixels[(size_t)row * w * 4], &whole->pixels[((size_t)(y + row) * bw + x) * 4], (size_t)w * 4);
		cut = true;
	}
	bool written = pixels && store_path(name, path) &&
		(cut || draw_pattern_sized(&pattern, settings->look.size, w, h, pixels)) && png_write(path, pixels, w, h);
	free(pixels);
	if (!written) return false;
	/* Filled, or Windows would leave bars on a monitor that's turned while it's being set. */
	IDesktopWallpaper_SetPosition(desktop, DWPOS_FILL);
	if (FAILED(IDesktopWallpaper_SetWallpaper(desktop, monitor, path))) {
		DeleteFileW(path);
		return false;
	}
	wchar_t key[SCREEN_KEY];
	store_key(monitor, key);
	store_set(FILES, key, name);
	if (what == RENDER_PREVIOUS) {
		if (drawn) keep_exact(settings, monitor, before);
		store_go_back(monitor);
	}
	/* An earlier seed may give another now, when the choices have changed. */
	if (what == RENDER_NEXT) {
		/* What was shown until now stays that, whatever is chosen later: for Previous and the gallery. */
		if (drawn) keep_exact(settings, monitor, before);
		store_set_seed(monitor, seed);
	}
	if (what != RENDER_NEXT) store_replace_seed(monitor, seed);
	if (pattern.set == SET_ACCENT) store_set_accent(monitor, settings->accent_colors);
	return true;
}

/* The seed to draw again, or to go back to, when all monitors have the same: that of the first
 * one that has any. */
static bool seed_for_all(IDesktopWallpaper *desktop, wchar_t **monitors, int count,
	enum Render what, uint64_t *seed) {
	for (int i = 0; i < count; i++) {
		if (what == RENDER_SAME ? shows_ours(desktop, monitors[i]) && store_seed(monitors[i], seed) :
			store_seed_before(monitors[i], seed))
			return true;
	}
	return false;
}

/* A seed for a new picture: unlike those the other monitors are getting, and unlike the last few that
 * this one had. */
static uint64_t seed_unlike(IDesktopWallpaper *desktop, const Settings *settings, const wchar_t *monitor,
	const uint64_t *chosen, int count) {
	Recent recent;
	store_recent(monitor, &recent);
	uint64_t others[MOST_MONITORS + RECENT_COUNT], seed;
	memcpy(others, chosen, (size_t)count * sizeof *chosen);
	memcpy(&others[count], recent.seeds, (size_t)recent.count * sizeof *others);
	int all = count + recent.count;
	if (store_bring_back(settings, others, all, recent.count ? recent.seeds : NULL, &seed)) return seed;
	RECT place = {0};
	IDesktopWallpaper_GetMonitorRECT(desktop, monitor, &place);
	settings_pick_good(settings, store_new_seed(), others, all, place.right - place.left, place.bottom - place.top, &seed);
	return seed;
}

/* The picture that a monitor was last given, on whichever virtual desktop, if it's still there. */
static bool last_given(const wchar_t *monitor, wchar_t path[PATH_ROOM]) {
	wchar_t key[SCREEN_KEY], name[PATH_ROOM];
	store_key(monitor, key);
	store_get(FILES, key, name);
	return *name && !wcschr(name, L'\\') && store_path(name, path) && is_file(path);
}

/* Takes away those pictures that no monitor shows any more; `all` also those that were given last. */
static void tidy(IDesktopWallpaper *desktop, wchar_t **monitors, int count, const wchar_t *which, bool all) {
	wchar_t pattern[PATH_ROOM], path[PATH_ROOM], given[PATH_ROOM];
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
			for (int i = 0; i < count; i++)
				used |= (shown[i] && lstrcmpiW(shown[i], path) == 0) ||
					(!all && last_given(monitors[i], given) && lstrcmpiW(given, path) == 0);
			if (!used) store_delete(path);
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
	tidy(desktop, monitors, count, L"wall-*.png", true);
	tidy(desktop, monitors, count, L"before-*", true);
	tidy(desktop, monitors, count, L"link-*.txt", true);
	for (int i = 0; i < count; i++) com_free(monitors[i]);
	IDesktopWallpaper_Release(desktop);
}

/* The box round all the monitors there are. False if a picture of it would be too large. */
static bool box_of(IDesktopWallpaper *desktop, wchar_t **monitors, int count, RECT *box) {
	bool any = false;
	for (int i = 0; i < count; i++) {
		RECT place;
		if (IDesktopWallpaper_GetMonitorRECT(desktop, monitors[i], &place) != S_OK || place.right <= place.left ||
			place.bottom <= place.top)
			continue;
		if (!any) *box = place;
		else UnionRect(box, box, &place);
		any = true;
	}
	int w = box->right - box->left, h = box->bottom - box->top;
	return any && w <= RASTER_MOST && h <= RASTER_MOST && (int64_t)w * h <= WHOLE_MOST;
}

/* One picture for all of them. */
static bool draw_whole(IDesktopWallpaper *desktop, wchar_t **monitors, int count, const Settings *settings,
	Whole *whole) {
	if (!box_of(desktop, monitors, count, &whole->box)) return false;
	int w = whole->box.right - whole->box.left, h = whole->box.bottom - whole->box.top;
	whole->pixels = malloc((size_t)w * h * 4);
	return whole->pixels && draw_pattern_sized(&whole->pattern, settings->look.size, w, h, whole->pixels);
}

/* Says once that a picture of the user's own is left as it is, and how to change that. */
static void tell_left_alone(int count, bool any_other) {
	wchar_t told[PATH_ROOM];
	store_get(L"state", L"left-alone", told);
	if (!count) {
		if (*told) store_set(L"state", L"left-alone", NULL);
		return;
	}
	if (*told) return;
	store_set(L"state", L"left-alone", L"1");
	HWND tray = FindWindowW(TRAY_CLASS, NULL);
	if (tray) PostMessageW(tray, TRAY_TOLD, TOLD_LEFT_ALONE, any_other);
}

static int by_place(const void *a, const void *b) {
	const RECT *one = &((const Placed *)a)->at, *other = &((const Placed *)b)->at;
	return one->left != other->left ? (one->left > other->left) - (one->left < other->left) :
		(one->top > other->top) - (one->top < other->top);
}

/* Puts monitors in order, from left to right, and says where each is. */
static void arrange(Placed *placed, int n) {
	qsort(placed, (size_t)n, sizeof *placed, by_place);
	/* One above the other, if they're as far across. */
	bool stacked = n == 2 && placed[0].at.right > placed[1].at.left + (placed[1].at.right - placed[1].at.left) / 2;
	if (stacked && placed[0].at.top > placed[1].at.top) {
		Placed kept = placed[0];
		placed[0] = placed[1];
		placed[1] = kept;
	}
	for (int i = 0; i < n; i++)
		placed[i].screen.place = n == 1 ? PLACE_ONLY : stacked ? (i ? PLACE_BOTTOM : PLACE_TOP) :
			n > 3 ? PLACE_NUMBERED + i : i == 0 ? PLACE_LEFT : i == n - 1 ? PLACE_RIGHT : PLACE_MIDDLE;
}

/* A monitor and what it shows. */
static Placed placed_of(IDesktopWallpaper *desktop, const Settings *settings, const wchar_t *monitor) {
	Placed one = {.ours = shows_ours(desktop, monitor) && store_seed(monitor, &one.seed)};
	store_key(monitor, one.screen.key);
	IDesktopWallpaper_GetMonitorRECT(desktop, monitor, &one.at);
	if (!one.ours) return one;
	Settings own = *settings;
	store_accent(monitor, own.accent_colors);
	memcpy(one.accent, own.accent_colors, sizeof one.accent);
	Pattern p = store_pick(&own, one.seed, &one.seed);
	if (!seed_is_link(one.seed)) one.seed = seed_exact(one.seed, p.set);
	one.screen.kind = (int)p.kind;
	one.screen.set = p.set;
	uint64_t before;
	one.screen.any_before = store_seed_before(monitor, &before);
	return one;
}

/* Notes what each monitor shows, for the tray's menu. All alike are noted as one. */
static void note_screens(IDesktopWallpaper *desktop, const Settings *settings, wchar_t **monitors, int count) {
	Placed placed[SCREENS_MOST];
	Screen screens[SCREENS_MOST];
	int n = 0;
	bool alike = true;
	for (int i = 0; i < count && n < SCREENS_MOST; i++) {
		placed[n] = placed_of(desktop, settings, monitors[i]);
		if (!placed[n].ours) continue;
		alike &= seeds_alike(placed[n].seed, placed[0].seed);
		n++;
	}
	arrange(placed, n);
	if (alike && n > 1) n = 1, placed[0].screen.place = PLACE_ONLY;
	for (int i = 0; i < n; i++) screens[i] = placed[i].screen;
	store_set_screens(screens, n);
}

static bool across;

void desktop_across(void) { across = true; }

/* Whether the last one went across all monitors though the settings have one for each. */
static bool is_across(void) {
	wchar_t text[PATH_ROOM];
	store_get(L"state", L"across", text);
	return *text != 0;
}

bool desktop_look(Desk *desk) {
	IDesktopWallpaper *desktop = open_desktop();
	*desk = (Desk){0};
	if (!desktop) return false;
	Settings settings = store_load();
	wchar_t *monitors[MOST_MONITORS], *attached[MOST_MONITORS];
	int all = monitors_of(desktop, monitors), count = 0;
	for (int i = 0; i < all; i++)
		if (count < SCREENS_MOST && is_attached(desktop, monitors[i])) attached[count++] = monitors[i];
	for (int i = 0; i < count; i++) desk->list[i] = placed_of(desktop, &settings, attached[i]);
	arrange(desk->list, count);
	desk->count = count;
	desk->can_span = count > 1 && box_of(desktop, attached, count, &desk->all);
	desk->spanned = desk->can_span && (settings.span || is_across());
	for (int i = 0; i < all; i++) com_free(monitors[i]);
	IDesktopWallpaper_Release(desktop);
	return count > 0;
}

bool desktop_render(enum Render what, const uint64_t *wanted) {
	HANDLE turn = take_turn();
	if (!turn) return false;
	IDesktopWallpaper *desktop = open_desktop();
	bool any = false;
	if (desktop && desktop_backup(what != RENDER_SAME && what != RENDER_PREVIOUS)) {
		Settings settings = store_load();
		wchar_t *all[MOST_MONITORS], *monitors[MOST_MONITORS];
		int all_count = monitors_of(desktop, all), count = 0;
		/* Those that aren't there now have no say in what's drawn. */
		wchar_t *attached[MOST_MONITORS];
		int attached_count = 0, left_alone = 0;
		bool due = what == RENDER_DUE;
		if (due) what = RENDER_NEXT;
		for (int i = 0; i < all_count; i++) {
			if (!is_attached(desktop, all[i])) continue;
			attached[attached_count++] = all[i];
			if (!is_for(all[i])) continue;
			/* Nobody asked for this change, so a picture that the user has chosen stays. */
			if (due && is_users_own(desktop, all[i])) left_alone++;
			else monitors[count++] = all[i];
		}
		tell_left_alone(left_alone, count > 0);
		uint64_t seed = store_new_seed(), chosen[2 * MOST_MONITORS];
		int others = 0;
		/* What the other monitors keep. */
		for (int i = 0; only_on && i < attached_count; i++)
			if (!is_for(attached[i]) && store_seed(attached[i], &chosen[others])) others++;
		const bool spans = settings.span || (what == RENDER_SAME ? is_across() : across);
		bool for_all = (settings.one_for_all || spans) && !only_on, given = false, forward = false;
		uint64_t ahead;
		for (int i = 0; what == RENDER_FORWARD && i < count; i++) forward |= store_ahead(monitors[i], &ahead, false);
		if (what == RENDER_FORWARD) what = RENDER_NEXT;
		for (int i = 0; what == RENDER_NEXT && !forward && i < count; i++) store_forget_ahead(monitors[i]);
		if (what == RENDER_NEXT) {
			if (wanted) seed = *wanted;
			given = wanted || (!only_on && store_take_wanted(&seed));
			/* The same for all: what the first that has any went back from. */
			for (int i = count - 1; for_all && forward && i >= 0; i--)
				if (store_ahead(monitors[i], &ahead, true)) seed = ahead, given = true;
			if (for_all && !given && count > 0) seed = seed_unlike(desktop, &settings, monitors[0], chosen, 0);
			for_all |= given;
		} else if (for_all) {
			for_all = seed_for_all(desktop, monitors, count, what, &seed);
		}
		Whole whole = {0}, *one = spans && count > 1 && count == attached_count && for_all ? &whole : NULL;
		if (one) {
			Look look = look_now(&settings);
			whole.pattern = store_pick(&settings, seed, &whole.seed);
			look_colors(&whole.pattern, &look);
			one = draw_whole(desktop, monitors, count, &settings, &whole) ? &whole : NULL;
		}
		for (int i = 0; i < count; i++) {
			if (!for_all && forward) {
				if (!store_ahead(monitors[i], &seed, true)) continue; /* it's at its newest already */
			} else if (!for_all) seed = chosen[others] = seed_unlike(desktop, &settings, monitors[i], chosen, others), others++;
			any |= draw_monitor(desktop, &settings, monitors[i], i, what, seed, for_all, one);
		}
		free(whole.pixels);
		if (what != RENDER_SAME) store_set(L"state", L"across", one && !settings.span ? L"1" : NULL);
		tidy(desktop, all, all_count, L"wall-*.png", false);
		if (settings.night_dims) {
			SYSTEMTIME now;
			GetLocalTime(&now);
			store_set(L"state", L"night", night_at(&settings, now.wHour * 60 + now.wMinute) ? L"1" : L"0");
		} else store_set(L"state", L"night", NULL);
		/* Which of the two they were chosen for. */
		if (!settings.tone) store_set(L"state", L"mode", NULL);
		else if (what == RENDER_NEXT && any) store_set(L"state", L"mode", settings_wants_dark(&settings, settings.dark_now) ? L"1" : L"0");
		if (attached_count) store_set_attached(attached, attached_count);
		note_screens(desktop, &settings, attached, attached_count);
		for (int i = 0; i < all_count; i++) com_free(all[i]);
	}
	if (desktop) IDesktopWallpaper_Release(desktop);
	end_turn(turn);
	return any;
}

#define DESKTOP_LOOKS 3
#define DESKTOP_LOOK_MS 400

void desktop_same_here(void) {
	HANDLE turn = take_turn();
	if (!turn) return;
	IDesktopWallpaper *desktop = open_desktop();
	wchar_t *monitors[MOST_MONITORS], path[PATH_ROOM];
	int count = desktop ? monitors_of(desktop, monitors) : 0;
	/* Explorer may only say which picture this desktop has some time after it was switched to. */
	for (int look = 0; look < DESKTOP_LOOKS && count; look++) {
		if (look) Sleep(DESKTOP_LOOK_MS);
		for (int i = 0; i < count; i++) {
			wchar_t *now = NULL;
			if (!is_attached(desktop, monitors[i]) || !last_given(monitors[i], path) ||
				FAILED(IDesktopWallpaper_GetWallpaper(desktop, monitors[i], &now)))
				continue;
			if (!now || lstrcmpiW(now, path) != 0) {
				IDesktopWallpaper_SetPosition(desktop, DWPOS_FILL);
				IDesktopWallpaper_SetWallpaper(desktop, monitors[i], path);
			}
			com_free(now);
		}
	}
	for (int i = 0; i < count; i++) com_free(monitors[i]);
	if (desktop) IDesktopWallpaper_Release(desktop);
	end_turn(turn);
}

/* Whether a monitor is the main one, which has the corner that places are counted from. */
static bool is_main(const RECT *place) { return place->left == 0 && place->top == 0; }

bool desktop_main_seed(uint64_t *seed, uint32_t accent[4]) {
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return false;
	wchar_t *monitors[MOST_MONITORS];
	int count = monitors_of(desktop, monitors);
	bool found = false;
	for (int i = 0; i < count; i++) {
		RECT place;
		if (!found && IDesktopWallpaper_GetMonitorRECT(desktop, monitors[i], &place) == S_OK && is_main(&place) &&
			shows_ours(desktop, monitors[i]) && store_seed(monitors[i], seed)) {
			found = true;
			store_accent(monitors[i], accent);
		}
		com_free(monitors[i]);
	}
	IDesktopWallpaper_Release(desktop);
	return found;
}

/* Shows a file in its folder. */
static void show_file(const wchar_t *path) {
	wchar_t explorer[MAX_PATH + 16], words[PATH_ROOM + 16];
	UINT length = GetWindowsDirectoryW(explorer, MAX_PATH);
	if (length == 0 || length >= MAX_PATH) return;
	wcscat(explorer, L"\\explorer.exe");
	_snwprintf(words, ARRAYSIZE(words), L"/select,\"%ls\"", path);
	ShellExecuteW(NULL, L"open", explorer, words, NULL, SW_SHOWNORMAL);
}

/* FOLDERID_Pictures */
static const GUID PICTURES = {0x33e28130, 0x4e1e, 0x4676,
	{0x83, 0x5a, 0x98, 0x39, 0x5c, 0x3b, 0xc3, 0xbb}};

#define SAVED_SIDE 7680 /* the longer side of a saved picture, unless the monitor's is longer */
#define WIDE_H 4320      /* and the other, when it's to be 16:9 */
#define PHONE_W 1080     /* a phone's screen, whose shapes are as large as on a monitor */
#define PHONE_H 2340
#define PHONE_SIDE 4680  /* and how high its picture is saved */

/* A pattern on the desktop, as seeds and settings have it, and the monitor it's on. */
typedef struct {
	uint64_t seed;
	int w, h, percent;
	int side; /* the longer side that it's saved with, if that isn't SAVED_SIDE */
	bool main;
	Pattern pattern;
} Shown;

/* As large as the screen it's for: that of a monitor, unless another shape is asked for. */
static void give_shape(Shown *shown, int shape) {
	if (shape == SAVE_WIDE) shown->w = SAVED_SIDE, shown->h = WIDE_H;
	if (shape == SAVE_PHONE) shown->w = PHONE_W, shown->h = PHONE_H, shown->side = PHONE_SIDE;
}

static SIZE for_screen;

void desktop_for_screen(int w, int h) { for_screen = (SIZE){w, h}; }

/* A pattern that needn't be on the desktop, as the main monitor would have it, or another that was named. */
static int one_shown(Shown shown[], uint64_t seed, int shape) {
	Settings settings = store_shared();
	*shown = (Shown){.w = GetSystemMetrics(SM_CXSCREEN), .h = GetSystemMetrics(SM_CYSCREEN), .percent = settings.look.size, .main = true};
	if (for_screen.cx > 0 && for_screen.cy > 0) shown->w = for_screen.cx, shown->h = for_screen.cy;
	shown->pattern = store_pick(&settings, seed, &shown->seed);
	look_colors(&shown->pattern, &settings.look);
	give_shape(shown, shape);
	return shown->w > 0 && shown->h > 0;
}

/* The patterns that the monitors show now, each once for a size. */
static int all_shown(Shown shown[MOST_MONITORS], int shape) {
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return 0;
	Settings settings = store_load();
	wchar_t *monitors[MOST_MONITORS];
	int monitor_count = monitors_of(desktop, monitors), count = 0;
	for (int i = 0; i < monitor_count; i++) {
		RECT place;
		Shown one = {.percent = settings.look.size};
		if (IDesktopWallpaper_GetMonitorRECT(desktop, monitors[i], &place) == S_OK && is_for(monitors[i]) &&
			shows_ours(desktop, monitors[i]) && store_seed(monitors[i], &one.seed)) {
			one.w = place.right - place.left;
			one.h = place.bottom - place.top;
			one.main = is_main(&place);
			store_accent(monitors[i], settings.accent_colors);
			one.pattern = store_pick(&settings, one.seed, &one.seed);
			look_colors(&one.pattern, &settings.look);
			bool again = one.w < 1 || one.h < 1;
			if (!again) give_shape(&one, shape);
			for (int k = 0; k < count; k++)
				again |= shown[k].seed == one.seed && shown[k].w == one.w && shown[k].h == one.h;
			if (!again) shown[count++] = one;
		}
	}
	/* One picture across all of them is as large as they are together. */
	RECT box;
	if ((settings.span || is_across()) && !only_on && monitor_count > 1 && count && shape == SAVE_AS_MONITOR && box_of(desktop, monitors, monitor_count, &box)) {
		shown[0].w = box.right - box.left;
		shown[0].h = box.bottom - box.top;
		count = 1;
	}
	for (int i = 0; i < monitor_count; i++) com_free(monitors[i]);
	IDesktopWallpaper_Release(desktop);
	return count;
}

/* One, or what the monitors show now; to be freed. So many are too large for a stack. */
static Shown *shown_now(const uint64_t *seed, int shape, int *count) {
	Shown *shown = calloc(seed ? 1 : MOST_MONITORS, sizeof *shown);
	*count = !shown ? 0 : seed ? one_shown(shown, *seed, shape) : all_shown(shown, shape);
	return shown;
}

/* Draws one large into a new file in a folder. */
static bool save_large(const Shown *shown, const wchar_t *folder, wchar_t path[PATH_ROOM]) {
	int longer = shown->w > shown->h ? shown->w : shown->h;
	int side = shown->side ? shown->side : longer > SAVED_SIDE ? longer : SAVED_SIDE;
	int w = MulDiv(shown->w, side, longer), h = MulDiv(shown->h, side, longer);
	if (w < 1 || h < 1) return false;
	/* One that's there stays: it may have been drawn with other choices. */
	for (int copy = 1;; copy++) {
		wchar_t again[16] = L"";
		if (copy > 1) _snwprintf(again, ARRAYSIZE(again), L" %d", copy);
		int length = _snwprintf(path, PATH_ROOM, L"%ls\\" APP_NAME L" %hs, %hs (%d x %d)%ls.png", folder,
			KINDS[shown->pattern.kind].name, pattern_colors_name(&shown->pattern), w, h, again);
		if (length <= 0 || length >= PATH_ROOM) return false;
		if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) break;
	}
	uint8_t *pixels = malloc((size_t)w * h * 4);
	bool done = pixels &&
		draw_preview_of(&shown->pattern, shown->percent, shown->w, shown->h, w, h, pixels);
	if (done && !png_write(path, pixels, w, h)) {
		DeleteFileW(path);
		done = false;
	}
	free(pixels);
	return done;
}

bool desktop_save_pictures(const uint64_t *seed) {
	wchar_t folder[PATH_ROOM], path[PATH_ROOM], *found = NULL;
	if (FAILED(SHGetKnownFolderPath(&PICTURES, KF_FLAG_CREATE, NULL, &found))) return false;
	int length = _snwprintf(folder, PATH_ROOM, L"%ls\\" APP_NAME, found);
	com_free(found);
	if (length < 0 || length >= PATH_ROOM) return false;
	int count;
	Shown *shown = shown_now(seed, (seed ? store_shared() : store_load()).save_shape, &count);
	if (count) CreateDirectoryW(folder, NULL);
	bool all = count > 0;
	for (int i = 0; i < count && all; i++) all = save_large(&shown[i], folder, path);
	free(shown);
	if (all) show_file(path);
	return all;
}

/* Puts something on the clipboard, which has the memory from then on; it's freed if it can't be. */
static bool copy(UINT format, HGLOBAL memory) {
	/* The clipboard wants a window for its owner, and may be in use for a moment. */
	HWND owner = CreateWindowExW(0, L"STATIC", NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
	bool open = false, done = false;
	for (int tries = 0; owner && !open && tries < 20; tries++) {
		open = OpenClipboard(owner);
		if (!open) Sleep(50);
	}
	if (open) {
		done = EmptyClipboard() && SetClipboardData(format, memory);
		CloseClipboard();
	}
	if (!done) GlobalFree(memory); /* or else it's the clipboard's now */
	if (owner) DestroyWindow(owner);
	return done;
}

static bool copy_text(const char *text) {
	size_t length = strlen(text) + 1;
	HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, length * sizeof(wchar_t));
	wchar_t *wide = memory ? GlobalLock(memory) : NULL;
	if (!wide) return false;
	for (size_t i = 0; i < length; i++) wide[i] = (wchar_t)text[i];
	GlobalUnlock(memory);
	return copy(CF_UNICODETEXT, memory);
}

bool desktop_copy_picture(const uint64_t *seed) {
	int count, at = 0;
	Shown *shown = shown_now(seed, SAVE_AS_MONITOR, &count);
	if (!count) {
		free(shown);
		return false;
	}
	/* There's room for one: the main monitor's. */
	for (int i = 0; i < count; i++)
		if (shown[i].main) at = i;
	int w = shown[at].w, h = shown[at].h;
	size_t stride = ((size_t)w * 3 + 3) / 4 * 4;
	uint8_t *pixels = malloc((size_t)w * h * 4);
	HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, sizeof(BITMAPINFOHEADER) + stride * h);
	BITMAPINFOHEADER *header = memory ? GlobalLock(memory) : NULL;
	bool drawn = pixels && header && draw_preview_of(&shown[at].pattern, shown[at].percent, w, h, w, h, pixels);
	if (drawn) {
		/* Three bytes for each pixel, as some programs would take the fourth for how opaque it is. The
		 * bottom row comes first. */
		*header = (BITMAPINFOHEADER){.biSize = sizeof *header, .biWidth = w, .biHeight = h, .biPlanes = 1,
			.biBitCount = 24, .biCompression = BI_RGB, .biSizeImage = (DWORD)(stride * h)};
		for (int y = 0; y < h; y++) {
			uint8_t *to = (uint8_t *)(header + 1) + stride * (size_t)(h - 1 - y);
			const uint8_t *from = &pixels[(size_t)y * w * 4];
			for (int x = 0; x < w; x++) memcpy(&to[x * 3], &from[x * 4], 3);
			memset(&to[w * 3], 0, stride - (size_t)w * 3);
		}
	}
	free(pixels);
	free(shown);
	if (header) GlobalUnlock(memory);
	if (drawn) return copy(CF_DIB, memory);
	if (memory) GlobalFree(memory);
	return false;
}

int desktop_copy_links(const uint64_t *seed) {
	int count;
	Shown *shown = shown_now(seed, SAVE_AS_MONITOR, &count);
	char *text = calloc((size_t)count + 1, LINK_ROOM + 2);
	bool done = text && count > 0;
	for (int i = 0; i < count && done; i++) {
		char link[LINK_ROOM];
		done = link_make(&shown[i].pattern, shown[i].percent, shown[i].w, shown[i].h, link);
		if (done && i) strcat(text, "\r\n");
		if (done) strcat(text, link);
	}
	done = done && copy_text(text);
	free(shown);
	free(text);
	return done ? count : 0;
}

bool desktop_is_busy(void) {
	QUERY_USER_NOTIFICATION_STATE state;
	if (FAILED(SHQueryUserNotificationState(&state))) return false;
	return state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN ||
		state == QUNS_PRESENTATION_MODE;
}

/* --- Favourites, and links opened --- */

int desktop_favourite(void) {
	IDesktopWallpaper *desktop = open_desktop();
	if (!desktop) return 0;
	Settings settings = store_load();
	wchar_t *monitors[MOST_MONITORS];
	int count = monitors_of(desktop, monitors), shown = 0, known = 0;
	uint64_t seeds[MOST_MONITORS];
	for (int i = 0; i < count; i++) {
		uint64_t seed, used;
		if (is_attached(desktop, monitors[i]) && is_for(monitors[i]) && shows_ours(desktop, monitors[i]) &&
			store_seed(monitors[i], &seed)) {
			/* As it is now, whatever is chosen later. */
			if (!seed_is_link(seed)) {
				store_accent(monitors[i], settings.accent_colors);
				Pattern p = store_pick(&settings, seed, &used);
				seed = seed_exact(used, p.set);
				store_replace_seed(monitors[i], seed);
			}
			bool again = false;
			for (int k = 0; k < shown; k++) again |= seeds[k] == seed;
			if (!again) seeds[shown++] = seed;
		}
		com_free(monitors[i]);
	}
	IDesktopWallpaper_Release(desktop);
	for (int i = 0; i < shown; i++) known += store_is_favourite(seeds[i]);
	if (!shown) return 0;
	return known == shown ? -store_change_favourites(seeds, shown, false, &settings) :
		store_change_favourites(seeds, shown, true, &settings);
}

static enum Copied copied(const char *link, uint64_t *seed) {
	Pattern unused;
	enum LinkRead read = link_read_how(link, &unused);
	if (read == LINK_NEWER) return COPIED_NEWER;
	if (read == LINK_OTHER) return COPIED_OTHER;
	return store_add_link(link, seed) ? COPIED_LINK : COPIED_NONE;
}

enum Copied desktop_link_copied(uint64_t *seed) {
	HWND owner = CreateWindowExW(0, L"STATIC", NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
	bool open = false;
	for (int tries = 0; owner && !open && tries < 20; tries++) {
		open = OpenClipboard(owner);
		if (!open) Sleep(50);
	}
	static char text[LINK_TEXT_MOST + 1];
	text[0] = 0;
	if (open) {
		HANDLE data = GetClipboardData(CF_UNICODETEXT);
		const wchar_t *wide = data ? GlobalLock(data) : NULL;
		if (wide) {
			size_t length = 0;
			for (size_t room = GlobalSize(data) / sizeof *wide; length < room && wide[length] && length < LINK_TEXT_MOST; length++)
				text[length] = wide[length] < 128 ? (char)wide[length] : '?';
			text[length] = 0;
			GlobalUnlock(data);
		}
		CloseClipboard();
	}
	if (owner) DestroyWindow(owner);
	/* Only the link itself is kept. */
	char *at = strstr(text, "https://linjal.app/patterns#");
	if (!at) at = strstr(text, "linjal.app/patterns#");
	if (at) {
		char *end = at;
		while (*end && *end != ' ' && *end != '\r' && *end != '\n' && *end != '\t' && *end != '"') end++;
		*end = 0;
		return copied(at, seed);
	}
	char id[LINK_SHORT_ID + 1];
	if (!link_short_id(text, id)) return COPIED_NONE;
	char link[LINK_TEXT_MOST + 1]; /* not kept: a static one makes the program bigger */
	switch (fetch_short_link(id, link, sizeof link)) {
	case FETCH_DONE: return copied(link, seed);
	case FETCH_GONE: return COPIED_GONE;
	case FETCH_LARGE: return COPIED_OTHER;
	default: return COPIED_OFFLINE;
	}
}
