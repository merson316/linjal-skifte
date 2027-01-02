/* The part that's always running. It holds an icon, its settings and one timer; whatever
 * takes memory is done by starting the program again, which gives it all back at the end. */
#include "tray.h"

#include <shellapi.h>
#include <wtsapi32.h>

#include <stdio.h>
#include <string.h>

#include "core/schedule.h"
#include "desktop.h"
#include "install.h"
#include "store.h"
#include "ui.h"
#include "update.h"

#define TRAY_ICON (WM_APP + 4)
#define RENDER_MOST_MS 60000 /* then it's taken to have hung */
#define SETTLE_MS 2000       /* for a change of monitors to be over */

enum { TIMER_CHANGE = 1, TIMER_SETTLE, TIMER_ACCENT, TIMER_NIGHT, TIMER_ICON, TIMER_MODE };
#define ICON_AGAIN_MS 5000
#define ICON_TRIES 24
#define HOTKEY_NEXT 1
enum {
	MENU_NEXT = 1, MENU_PREVIOUS, MENU_SAVE, MENU_COPY, MENU_LINK, MENU_FAVOURITE, MENU_OPEN_LINK, MENU_PAUSE,
	MENU_SETTINGS, MENU_UPDATE, MENU_QUIT,
	MENU_MINUTES = 100, /* and on, one for each of MINUTES */
	MENU_SCREEN = 200,  /* and on, ten for each monitor: these */
};

enum { ON_NEXT, ON_PREVIOUS, ON_SAVE, ON_LINK, ON_FAVOURITE, ON_NO_KIND, ON_NO_SET, ON_COPY };

const wchar_t *const MINUTES_TEXT[MINUTES_COUNT] = {L"1 minute", L"5 minutes", L"15 minutes",
	L"30 minutes", L"1 hour", L"4 hours", L"12 hours", L"1 day"};

/* GUID_SESSION_DISPLAY_STATUS: of this user's own session, so also right over Remote Desktop. */
static const GUID DISPLAY_STATUS = {0x2b84c20e, 0xad23, 0x4ddf, {0x93, 0xdb, 0x05, 0xff, 0xbd, 0x7e, 0xfc, 0xa5}};
/* GUID_POWER_SAVING_STATUS, and GUID_ENERGY_SAVER_STATUS, which is in its place since Windows 11 24H2.
 * Both are 0 while it's off. */
static const GUID BATTERY_SAVER_STATUS = {0xe00958c0, 0xc213, 0x4ace, {0xac, 0x77, 0xfe, 0xcc, 0xed, 0x2e, 0xee, 0xa5}};
static const GUID ENERGY_SAVER_STATUS = {0x550e8400, 0xe29b, 0x41d4, {0xa7, 0x16, 0x44, 0x66, 0x55, 0x44, 0x00, 0x00}};

static struct {
	HWND window;
	HICON icon;
	UINT taskbar_created;
	Settings settings;
	bool locked, dark; /* somebody's away, or the display is off: nothing is drawn for nobody */
	int icon_tries;
	bool told_moved;
	HANDLE drawing;    /* the process that's drawing, if there's one */
	ULONGLONG started; /* when it was started, by awake_ms */
	bool redraw;       /* the monitors or settings changed: draw the same patterns again */
	enum Render asked; /* what the user asked for while it was drawing */
	uint64_t seed;     /* the pattern asked for, if has_seed */
	int night;         /* whether it was night when last looked: 1 if so, 0 if not, -1 not yet */
	int mode;          /* the same of Windows being dark, when the last new pattern was chosen */
	bool saving[2];    /* Windows' Energy saver is on, by each of the two ways it says so */
	bool clicked_twice; /* the button that's let go next was for a double click, which has been seen to */
	DWORD clicked;     /* when the icon was last clicked, by the time of messages */
	HKEY desktops;     /* where Windows keeps which virtual desktop is shown; NULL while that isn't watched */
	HANDLE switched;   /* set when it changes */
	BYTE desktop[16];  /* the one that was shown last */
	bool has_seed;
	wchar_t on[SCREEN_KEY];       /* the one monitor that's asked for, if it isn't all */
	Screen screens[SCREENS_MOST]; /* as the menu has them */
	int screen_count;
	bool told_update; /* the last note was of a new version: a click on it opens its page */
} tray;

HANDLE start_self(const wchar_t *words) {
	wchar_t path[PATH_ROOM], line[PATH_ROOM + 64];
	DWORD length = GetModuleFileNameW(NULL, path, PATH_ROOM);
	if (length == 0 || length >= PATH_ROOM) return NULL;
	if (_snwprintf(line, ARRAYSIZE(line), L"\"%ls\" %ls", path, words) < 0) return NULL;
	/* What wasn't asked for doesn't show the busy cursor, as Windows otherwise has it for seconds. */
	bool quiet = wcsncmp(words, L"--render", 8) == 0 || wcscmp(words, L"--look-for-update") == 0;
	STARTUPINFOW start = {.cb = sizeof start, .dwFlags = quiet ? STARTF_FORCEOFFFEEDBACK : 0};
	PROCESS_INFORMATION made;
	if (!CreateProcessW(path, line, NULL, NULL, FALSE, 0, NULL, NULL, &start, &made)) return NULL;
	CloseHandle(made.hThread);
	return made.hProcess;
}

static bool show_icon(DWORD action) {
	NOTIFYICONDATAW data = {.cbSize = sizeof data, .hWnd = tray.window, .uID = 1,
		.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP, .uCallbackMessage = TRAY_ICON,
		.hIcon = tray.icon};
	lstrcpynW(data.szTip, tray.settings.paused ? APP_TITLE L" (paused)\nRight-click to resume" :
		APP_TITLE L"\nClick for the next wallpaper",
		ARRAYSIZE(data.szTip));
	return Shell_NotifyIconW(action, &data);
}

/* While Windows is busy starting it may not take the icon in time, or take it and not say so. */
static void add_icon(void) {
	if (show_icon(NIM_ADD) || show_icon(NIM_MODIFY)) {
		KillTimer(tray.window, TIMER_ICON);
		return;
	}
	if (tray.icon_tries++ < ICON_TRIES) SetTimer(tray.window, TIMER_ICON, ICON_AGAIN_MS, NULL);
	else KillTimer(tray.window, TIMER_ICON);
}

/* As large as the taskbar's scale asks for, which can change. */
static void load_icon(HINSTANCE instance) {
	HWND taskbar = FindWindowW(L"Shell_TrayWnd", NULL);
	UINT dpi = taskbar ? GetDpiForWindow(taskbar) : 0;
	if (!dpi) dpi = GetDpiForSystem();
	HICON icon = LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
		GetSystemMetricsForDpi(SM_CXSMICON, dpi), GetSystemMetricsForDpi(SM_CYSMICON, dpi), 0);
	if (!icon) return;
	if (tray.icon) DestroyIcon(tray.icon);
	tray.icon = icon;
}

/* Milliseconds, but for the time that the PC was asleep. */
static ULONGLONG awake_ms(void) {
	ULONGLONG time = 0;
	QueryUnbiasedInterruptTime(&time);
	return time / 10000;
}

/* A note by the icon, as copying shows nothing by itself. */
static void tell(const wchar_t *title, const wchar_t *text) {
	NOTIFYICONDATAW data = {.cbSize = sizeof data, .hWnd = tray.window, .uID = 1, .uFlags = NIF_INFO,
		.dwInfoFlags = NIIF_NOSOUND | NIIF_RESPECT_QUIET_TIME};
	lstrcpynW(data.szInfoTitle, title, ARRAYSIZE(data.szInfoTitle));
	lstrcpynW(data.szInfo, text, ARRAYSIZE(data.szInfo));
	Shell_NotifyIconW(NIM_MODIFY, &data);
}

/* Windows lets a program's file be moved while it runs, and it can't start itself again then. */
static void tell_moved(void) {
	tray.told_update = false;
	tell(L"Skifte can't change the wallpaper", L"Skifte.exe may have been moved. Quit Skifte and start it again.");
}

static void tell_copied(int count) {
	tray.told_update = false;
	if (count > 1) tell(L"Links copied", L"One for each monitor.");
	else tell(L"Link copied", L"It opens on linjal.app.");
}

static void told(int what, int count) {
	char version[VERSION_ROOM];
	tray.told_update = what == TOLD_UPDATE && update_known(version);
	if (tray.told_update) {
		wchar_t title[64];
		_snwprintf(title, ARRAYSIZE(title), L"Skifte %hs is available", version);
		tell(title, L"Click to open the download page.");
	}
	if (what == TOLD_FULL) tell(L"Favourites are full", FAVOURITES_FULL);
	if (what == TOLD_ADDED) {
		static const wchar_t *const back[FAVOURITES_CHOICES] = {L"See them in the gallery.",
			L"It will be shown again sometimes.", L"It will be shown again often.", L"Only favourites are shown."};
		if (count > 1) tell(L"Added to favourites", L"One from each monitor.");
		else tell(L"Added to favourites", back[tray.settings.favourites]);
	}
	if (what == TOLD_LEFT_ALONE)
		tell(count ? L"One of your pictures was kept" : L"Your picture was kept",
			L"Choose Next wallpaper to replace it.");
	if (what == TOLD_LEFT_OUT)
		tell(L"Link opened", count & LEFT_MOTION ? L"Shown without its animation." :
			count & LEFT_FINISH ? L"Shown without its finish." : L"Shown without its margin or borders.");
	if (what == TOLD_PICTURE) tell(L"Picture copied", L"You can paste it in other apps.");
	if (what == TOLD_REMOVED) tell(L"Removed from favourites", L"It won't be shown again.");
	if (what == TOLD_NO_FAVOURITE) tell(L"Nothing to add", L"The wallpaper isn't from Skifte.");
	if (what == TOLD_NO_LINK)
		tell(L"No Linjal link copied", L"Copy one from linjal.app and try again.");
	if (what == TOLD_LINK_GONE) tell(L"Can't open link", L"It has expired or doesn't exist.");
	if (what == TOLD_NEWER_LINK)
		tell(L"Can't open link", L"It needs a newer version of Skifte.");
	if (what == TOLD_OTHER_LINK)
		tell(L"Can't open link", L"It's a grid of patterns or too large.");
	if (what == TOLD_OFFLINE)
		tell(L"Couldn't connect to linjal.app", L"Check your internet connection and try again.");
}

/* When one is wanted and no other program has it. */
static void take_hotkey(void) {
	UnregisterHotKey(tray.window, HOTKEY_NEXT);
	static const UINT keys[HOTKEY_CHOICES] = {0, 'N', 'S', 'P'};
	UINT key = keys[tray.settings.hotkey];
	bool taken = key && !RegisterHotKey(tray.window, HOTKEY_NEXT, MOD_WIN | MOD_ALT | MOD_NOREPEAT, key);
	store_set(L"state", L"hotkey-taken", taken ? L"1" : NULL);
}

/* The wallpaper is drawn again when night starts and ends, if it's to be dimmer. */
static void wait_for_night(void) {
	KillTimer(tray.window, TIMER_NIGHT);
	if (!tray.settings.night_dims) {
		tray.night = -1;
		return;
	}
	SYSTEMTIME now;
	GetLocalTime(&now);
	/* It may have started or ended while the PC was asleep, or the clock was changed. */
	int night = night_at(&tray.settings, now.wHour * 60 + now.wMinute);
	if (tray.night >= 0 && night != tray.night && store_last_change()) tray.redraw = true;
	tray.night = night;
	int minutes = night_change_in(&tray.settings, now.wHour * 60 + now.wMinute);
	SetCoalescableTimer(tray.window, TIMER_NIGHT, (UINT)(minutes * 60 - now.wSecond + 1) * 1000, NULL, 1000);
}

/* Whether changes are to wait to save power. */
static bool saves_power(void) {
	SYSTEM_POWER_STATUS power;
	if (!tray.settings.battery_waits) return false;
	if (tray.saving[0] || tray.saving[1]) return true;
	return tray.settings.battery_waits == BATTERY_ALWAYS && GetSystemPowerStatus(&power) && power.ACLineStatus == 0;
}

/* Has the tray hear of it when another virtual desktop is shown, if that's to have the same picture.
 * It costs nothing while nothing happens. Windows makes the key with the second desktop. */
static void watch_desktops(void) {
	if (tray.settings.all_desktops && !tray.desktops) {
		if (!tray.switched) tray.switched = CreateEventW(NULL, FALSE, FALSE, NULL);
		if (!tray.switched || RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops",
				0, KEY_NOTIFY | KEY_QUERY_VALUE, &tray.desktops) != ERROR_SUCCESS)
			tray.desktops = NULL;
		else if (RegNotifyChangeKeyValue(tray.desktops, FALSE, REG_NOTIFY_CHANGE_LAST_SET, tray.switched, TRUE) != ERROR_SUCCESS) {
			RegCloseKey(tray.desktops);
			tray.desktops = NULL;
		}
	} else if (!tray.settings.all_desktops && tray.desktops) {
		RegCloseKey(tray.desktops);
		tray.desktops = NULL;
	}
}

static bool is_new(enum Render what) { return what != RENDER_SAME && what != RENDER_PREVIOUS; }

#define ACROSS L"across" /* in place of a monitor's key */

static void render(enum Render what) {
	if (tray.drawing) return;
	wchar_t words[80];
	const bool across = wcscmp(tray.on, ACROSS) == 0;
	if (what == RENDER_NEXT && tray.has_seed)
		_snwprintf(words, ARRAYSIZE(words), across ? L"--render across %I64u" : L"--render next %I64u", (unsigned long long)tray.seed);
	else wcscpy(words, what == RENDER_SAME ? L"--render same" :
		what == RENDER_PREVIOUS ? L"--render previous" :
		what == RENDER_DUE ? L"--render due" :
		what == RENDER_FORWARD ? L"--render forward" : L"--render next");
	if (what != RENDER_SAME && what != RENDER_DUE && *tray.on && !across) {
		wcscat(words, L" --on ");
		wcscat(words, tray.on);
	}
	if (what != RENDER_SAME) {
		tray.has_seed = false;
		tray.on[0] = 0;
	}
	tray.drawing = start_self(words);
	tray.started = awake_ms();
	if (!tray.drawing && !tray.told_moved) {
		tray.told_moved = true; /* once: it would be said at every change */
		tell_moved();
	}
	/* It'll be drawn as it's to look now. */
	if (tray.drawing && tray.settings.night_dims) {
		SYSTEMTIME now;
		GetLocalTime(&now);
		tray.night = night_at(&tray.settings, now.wHour * 60 + now.wMinute);
	}
	if (is_new(what)) tray.mode = tray.settings.tone ? settings_wants_dark(&tray.settings, ui_is_dark()) : -1;
	/* Failed or not, the next try is an interval away. */
	if (what != RENDER_SAME) {
		store_set_last_change(store_now());
		store_set_by_hand(what != RENDER_DUE);
	}
}

/* What the user asks for comes at once, or after what's being drawn. */
static void ask_on(enum Render what, const uint64_t *seed, const wchar_t *monitor) {
	lstrcpynW(tray.on, monitor, SCREEN_KEY);
	tray.has_seed = seed != NULL;
	if (seed) tray.seed = *seed;
	/* It's drawn as the settings and monitors are now. */
	if (is_new(what) && !*tray.on) tray.redraw = false;
	if (tray.drawing) tray.asked = what;
	else render(what);
}


static void ask(enum Render what, const uint64_t *seed) { ask_on(what, seed, L""); }

/* How far the clock on the wall is ahead of UTC now, in seconds. */
static int64_t clock_offset(void);

/* How much further ahead it was at another time, as before the clocks went back. */
static int64_t offset_then(int64_t when) {
	if (!when) return 0;
	uint64_t ticks = ((uint64_t)when + 11644473600) * 10000000;
	FILETIME utc = {(DWORD)ticks, (DWORD)(ticks >> 32)}, local;
	SYSTEMTIME there, here;
	if (!FileTimeToSystemTime(&utc, &there) || !SystemTimeToTzSpecificLocalTime(NULL, &there, &here) ||
		!SystemTimeToFileTime(&here, &local))
		return 0;
	int64_t ahead = (int64_t)((uint64_t)local.dwHighDateTime << 32 | local.dwLowDateTime) - (int64_t)ticks;
	/* What's under a second was lost on the way. */
	return (ahead + (ahead < 0 ? -5000000 : 5000000)) / 10000000 - clock_offset();
}

static int64_t clock_offset(void) {
	FILETIME utc, local;
	GetSystemTimeAsFileTime(&utc);
	if (!FileTimeToLocalFileTime(&utc, &local)) return 0;
	int64_t ahead = (int64_t)((uint64_t)local.dwHighDateTime << 32 | local.dwLowDateTime) -
		(int64_t)((uint64_t)utc.dwHighDateTime << 32 | utc.dwLowDateTime);
	return ahead / 10000000;
}

static void start_and_forget(const wchar_t *words) {
	HANDLE process = start_self(words);
	if (process) CloseHandle(process);
	else if (tray.window) tell_moved();
}

/* Once a week, when something else has woken the tray anyway: no timer of its own. */
static void look_for_update(void) {
	if (tray.settings.updates && !tray.locked && !tray.dark && !desktop_is_busy() && update_due(store_now()))
		start_and_forget(L"--look-for-update");
}

/* Whether patterns are to be dark and the last new one was chosen to be light, or the other way round: Windows has
 * changed, or the setting. */
static bool is_other_mode(void) {
	return tray.settings.tone && !tray.settings.paused && store_last_change() &&
		tray.mode != settings_wants_dark(&tray.settings, ui_is_dark());
}

/* Works out what's next, after anything that could change it. */
static void plan(void) {
	KillTimer(tray.window, TIMER_CHANGE);
	watch_desktops();
	if (tray.asked && !tray.drawing) {
		enum Render what = tray.asked;
		tray.asked = RENDER_NONE;
		if (is_new(what) && !*tray.on) tray.redraw = false;
		render(what);
	}
	bool away = tray.locked || tray.dark;
	bool other_mode = !tray.drawing && !away && !saves_power() && is_other_mode();
	/* A game may have changed the monitors itself: not while it's running. */
	if ((tray.redraw || other_mode) && !tray.drawing && !away && desktop_is_busy()) {
		SetCoalescableTimer(tray.window, TIMER_CHANGE, 60000, NULL, 1000);
		return;
	}
	look_for_update();
	if (other_mode) {
		tray.redraw = false;
		render(RENDER_DUE);
		if (tray.drawing) return;
	}
	int64_t now = store_now(), last = store_last_change(), anchor = schedule_anchor(last, now);
	if (anchor != last) store_set_last_change(anchor);
	Moment moment = {.last_change = anchor, .now = now, .offset = clock_offset(), .offset_then = offset_then(anchor),
		.minutes = tray.settings.wallpaper_minutes, .paused = tray.settings.paused,
		.locked = away, .by_hand = store_by_hand(),
		.on_battery = saves_power(), .drawing = tray.drawing != NULL};
	Plan next = schedule_plan(&moment);
	/* The same again, unless there's to be another anyway. */
	if (tray.redraw && !tray.drawing && !away) {
		tray.redraw = false;
		if (!next.draw) render(RENDER_SAME);
		moment.drawing = tray.drawing != NULL;
		next = schedule_plan(&moment);
	}
	if (next.draw && desktop_is_busy()) {
		moment.busy = true;
		next = schedule_plan(&moment);
	}
	if (next.draw) {
		render(RENDER_DUE);
		if (tray.drawing) return;
		/* It couldn't be started: again when the next one is due. */
		moment.last_change = now;
		moment.offset_then = 0;
		moment.by_hand = false;
		next = schedule_plan(&moment);
	}
	if (next.wait_seconds >= 0) {
		/* On the clock, but for the second that lets Windows wake once for several programs. */
		SetCoalescableTimer(tray.window, TIMER_CHANGE, (UINT)next.wait_seconds * 1000, NULL, 1000);
	}
}

static void finish_drawing(void) {
	CloseHandle(tray.drawing);
	tray.drawing = NULL;
	plan();
}

/* The palette is for a dark menu; without one Windows' own colours do. */
static void add_item(HMENU menu, int item, const wchar_t *text, wchar_t icon, HBITMAP *icons,
	const Palette *palette, bool off) {
	int size = GetSystemMetrics(SM_CXSMICON);
	MENUITEMINFOW info = {.cbSize = sizeof info,
		.fMask = MIIM_ID | MIIM_STRING | MIIM_STATE | MIIM_BITMAP, .wID = (UINT)item,
		.fState = off ? MFS_GRAYED : MFS_ENABLED, .dwTypeData = (wchar_t *)text};
	COLORREF color = GetSysColor(off ? COLOR_GRAYTEXT : COLOR_MENUTEXT);
	if (palette) color = off ? palette->off : palette->text;
	info.hbmpItem = icons[item] = ui_menu_icon(icon, size, color);
	InsertMenuItemW(menu, (UINT)-1, TRUE, &info);
}

/* When the wallpaper changes next, in words. */
static void tell_next(wchar_t text[64]) {
	Moment moment = {.last_change = store_last_change(), .now = store_now(), .offset = clock_offset(),
		.offset_then = offset_then(store_last_change()),
		.minutes = tray.settings.wallpaper_minutes, .by_hand = store_by_hand()};
	int64_t left = schedule_due(&moment) - moment.now;
	int minutes = left > 0 ? (int)((left + 59) / 60) : 0;
	if (tray.settings.paused) wcscpy(text, L"Paused");
	else if (desktop_is_busy()) wcscpy(text, L"Waiting: full-screen app");
	else if (saves_power()) wcscpy(text, tray.saving[0] || tray.saving[1] ? L"Waiting: Energy saver" : L"Waiting: on battery");
	else if (minutes < 1) wcscpy(text, L"Next change soon");
	else if (minutes == 60) wcscpy(text, L"Next change in an hour");
	else if (minutes < 120)
		_snwprintf(text, 64, minutes == 1 ? L"Next change in a minute" : L"Next change in %d minutes",
			minutes);
	else _snwprintf(text, 64, L"Next change in %d hours", (minutes + 30) / 60);
}

/* Unticks what a screen shows, its pattern or its colours. False if that can't be: it isn't ticked, or nothing would be left. */
static bool untick(Settings *s, const Screen *one, bool kind) {
	const bool was = kind ? s->kinds >> one->kind & 1 : settings_uses(s, one->set);
	if (kind) s->kinds &= ~((uint64_t)1 << one->kind);
	else settings_use(s, one->set, false);
	return was && settings_possible(s);
}

void name_place(int place, wchar_t name[24]) {
	static const wchar_t *const places[PLACE_NUMBERED] = {L"", L"Left", L"Right", L"Middle", L"Top", L"Bottom"};
	if (place < PLACE_NUMBERED) wcscpy(name, places[place]);
	else _snwprintf(name, 24, L"Monitor %d", place - PLACE_NUMBERED + 1);
}

/* A menu of its own for each monitor that shows something else, named by what that is. */
static void add_screens(HMENU menu) {
	tray.screen_count = store_screens(tray.screens);
	for (int i = 0; i < tray.screen_count; i++) {
		const Screen *one = &tray.screens[i];
		wchar_t text[96], place[24];
		UINT_PTR base = (UINT_PTR)(MENU_SCREEN + i * 10);
		HMENU own = CreatePopupMenu();
		name_place(one->place, place);
		if (*place) wcscat(place, L":  ");
		/* With the same on all, the menu itself is for it. */
		if (one->place != PLACE_ONLY) {
			AppendMenuW(own, MF_STRING, base + ON_NEXT, L"&Next wallpaper");
			AppendMenuW(own, MF_STRING | (one->any_before ? 0 : MF_GRAYED), base + ON_PREVIOUS, L"Pre&vious wallpaper");
			AppendMenuW(own, MF_STRING, base + ON_SAVE, L"Save pi&cture");
			AppendMenuW(own, MF_STRING, base + ON_COPY, L"Cop&y picture");
			AppendMenuW(own, MF_STRING, base + ON_LINK, L"Copy &link");
			AppendMenuW(own, MF_STRING, base + ON_FAVOURITE, one->is_favourite ? L"Remove from &favourites" : L"Add to &favourites");
			AppendMenuW(own, MF_SEPARATOR, 0, NULL);
		}
		_snwprintf(text, ARRAYSIZE(text), L"Stop using %hs", KINDS[one->kind].name);
		Settings left = tray.settings;
		AppendMenuW(own, MF_STRING | (untick(&left, one, true) ? 0 : MF_GRAYED), base + ON_NO_KIND, text);
		if (set_is_offered(one->set)) {
			_snwprintf(text, ARRAYSIZE(text), L"Stop using %hs", colors_name(one->set));
			left = tray.settings;
			AppendMenuW(own, MF_STRING | (untick(&left, one, false) ? 0 : MF_GRAYED), base + ON_NO_SET, text);
		}
		_snwprintf(text, ARRAYSIZE(text), L"%ls%hs  \x00b7  %hs", place, KINDS[one->kind].name, colors_name(one->set));
		AppendMenuW(menu, MF_POPUP, (UINT_PTR)own, text);
	}
	if (tray.screen_count) AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
}

static void show_menu(void) {
	POINT at;
	GetCursorPos(&at);
	Palette colors = ui_palette();
	const Palette *dark = ui_dark_menus() && colors.dark && !colors.contrast ? &colors : NULL;
	HBITMAP icons[MENU_QUIT + 1] = {0};
	wchar_t next[64];
	tell_next(next);
	bool paused = tray.settings.paused;
	HMENU menu = CreatePopupMenu(), every = CreatePopupMenu();
	AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, next);
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	if (store_last_change()) add_screens(menu);
	add_item(menu, MENU_NEXT, L"&Next wallpaper", 0xe72a, icons, dark, false);
	add_item(menu, MENU_PREVIOUS, L"Pre&vious wallpaper", 0xe72b, icons, dark, !store_any_before());
	add_item(menu, MENU_SAVE, L"Save pi&cture", 0xe74e, icons, dark, store_last_change() == 0);
	add_item(menu, MENU_COPY, L"Cop&y picture", 0xe8c8, icons, dark, store_last_change() == 0);
	add_item(menu, MENU_LINK, L"Copy &link", 0xe71b, icons, dark, store_last_change() == 0);
	bool favourite = store_last_change() && store_shown_are_favourites();
	add_item(menu, MENU_FAVOURITE, favourite ? L"Remove from &favourites" : L"Add to &favourites",
		favourite ? 0xeb52 : 0xeb51, icons, dark, store_last_change() == 0);
	add_item(menu, MENU_OPEN_LINK, L"&Open copied Linjal link", 0xe8a7, icons, dark, false);
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	for (int i = 0; i < MINUTES_COUNT; i++) {
		AppendMenuW(every, MF_STRING, (UINT_PTR)(MENU_MINUTES + i), MINUTES_TEXT[i]);
		if (MINUTES[i] == tray.settings.wallpaper_minutes)
			CheckMenuRadioItem(every, 0, (UINT)i, (UINT)i, MF_BYPOSITION);
	}
	AppendMenuW(menu, MF_POPUP, (UINT_PTR)every, L"Change &every");
	add_item(menu, MENU_PAUSE, paused ? L"&Resume" : L"&Pause", paused ? 0xe768 : 0xe769, icons, dark, false);
	char version[VERSION_ROOM];
	wchar_t get[48];
	if (update_known(version)) {
		_snwprintf(get, ARRAYSIZE(get), L"&Get Skifte %hs", version);
		add_item(menu, MENU_UPDATE, get, 0xe896, icons, dark, false);
	}
	add_item(menu, MENU_SETTINGS, L"&Settings...", 0xe713, icons, dark, false);
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	add_item(menu, MENU_QUIT, L"&Quit", 0xe7e8, icons, dark, false);
	SetMenuDefaultItem(menu, MENU_NEXT, FALSE);
	/* Without the first the menu wouldn't close on a click elsewhere, nor without the last. */
	SetForegroundWindow(tray.window);
	TrackPopupMenu(menu, TPM_RIGHTBUTTON, at.x, at.y, 0, tray.window, NULL);
	PostMessageW(tray.window, WM_NULL, 0, 0);
	DestroyMenu(menu);
	for (int i = 0; i <= MENU_QUIT; i++)
		if (icons[i]) DeleteObject(icons[i]);
}

static void quit(void) {
	/* Let a picture be finished first, or it could be set after Remove has put the old one back. */
	if (tray.drawing) WaitForSingleObject(tray.drawing, 10000);
	DestroyWindow(tray.window);
}

/* Changes one of the settings from the menu. */
static void set_from_menu(int item) {
	tray.settings = store_load();
	if (item == MENU_PAUSE) tray.settings.paused = !tray.settings.paused;
	else {
		tray.settings.wallpaper_minutes = MINUTES[item - MENU_MINUTES];
		tray.settings.paused = false; /* or it would seem to do nothing */
	}
	store_save_tray(&tray.settings);
	show_icon(NIM_MODIFY);
}

/* Unticks a pattern or a set of colours, and has another in its place. */
static void stop_using(const Screen *one, bool kind) {
	wchar_t title[64];
	Settings *s = &tray.settings;
	*s = store_load();
	if (!untick(s, one, kind) || !store_save(s)) {
		*s = store_load();
		return;
	}
	ask_on(RENDER_NEXT, NULL, one->place == PLACE_ONLY ? L"" : one->key);
	_snwprintf(title, ARRAYSIZE(title), L"%hs turned off", kind ? KINDS[one->kind].name : colors_name(one->set));
	tray.told_update = false;
	tell(title, L"You can turn it on again in the settings.");
}

/* One of the items for a single monitor. */
static void choose_on(const Screen *one, int what) {
	static const wchar_t *const words[] = {[ON_SAVE] = L"--save", [ON_LINK] = L"--link", [ON_COPY] = L"--copy", [ON_FAVOURITE] = L"--favourite"};
	wchar_t line[64];
	switch (what) {
	case ON_NEXT: ask_on(RENDER_FORWARD, NULL, one->key); return;
	case ON_PREVIOUS: ask_on(RENDER_PREVIOUS, NULL, one->key); return;
	case ON_NO_KIND: stop_using(one, true); return;
	case ON_NO_SET: stop_using(one, false); return;
	case ON_SAVE:
	case ON_LINK:
	case ON_COPY:
	case ON_FAVOURITE:
		_snwprintf(line, ARRAYSIZE(line), L"%ls --on %ls", words[what], one->key);
		start_and_forget(line);
	}
}

static void choose(int item) {
	switch (item) {
	case MENU_NEXT:
		tray.told_moved = false; /* asked for, so it's said again */
		ask(RENDER_FORWARD, NULL);
		break;
	case MENU_PREVIOUS: ask(RENDER_PREVIOUS, NULL); break;
	case MENU_SAVE: start_and_forget(L"--save"); break;
	case MENU_LINK: start_and_forget(L"--link"); break;
	case MENU_COPY: start_and_forget(L"--copy"); break;
	case MENU_FAVOURITE: start_and_forget(L"--favourite"); break;
	case MENU_OPEN_LINK: start_and_forget(L"--open-link"); break;
	case MENU_SETTINGS: start_and_forget(L"--settings"); break;
	case MENU_UPDATE: start_and_forget(L"--get-update"); break;
	case MENU_QUIT: quit(); return;
	case MENU_PAUSE: set_from_menu(item); break;
	default:
		if (item >= MENU_MINUTES && item < MENU_MINUTES + MINUTES_COUNT) set_from_menu(item);
		if (item >= MENU_SCREEN && item < MENU_SCREEN + tray.screen_count * 10)
			choose_on(&tray.screens[(item - MENU_SCREEN) / 10], (item - MENU_SCREEN) % 10);
	}
	plan();
}

/* Takes over settings that were saved. */
static void reload(void) {
	Settings before = tray.settings;
	tray.settings = store_load();
	bool alike = settings_look_alike(&before, &tray.settings) &&
		(before.one_for_all || !tray.settings.one_for_all);
	if (store_last_change() && !alike) tray.redraw = true;
	/* A pattern for each now, and they all have the same. */
	if (store_last_change() && before.one_for_all && !tray.settings.one_for_all) ask(RENDER_DUE, NULL);
	show_icon(NIM_MODIFY);
	take_hotkey();
	wait_for_night();
	plan();
}

/* A click gives another wallpaper, and so does a double click: one, not two. */
static void clicked(UINT message) {
	DWORD now = (DWORD)GetMessageTime();
	bool lately = tray.clicked && now - tray.clicked < GetDoubleClickTime() + 200;
	if (message == WM_LBUTTONDBLCLK) tray.clicked_twice = true;
	else if (tray.clicked_twice) {
		tray.clicked_twice = false;
		return;
	}
	if (message == WM_LBUTTONDBLCLK && lately) return;
	tray.clicked = now ? now : 1;
	choose(MENU_NEXT);
}

/* A monitor's key from a number, which is how messages have it; 0 is none. */
static void key_of(uint64_t number, wchar_t key[SCREEN_KEY]) {
	key[0] = 0;
	if (number) _snwprintf(key, SCREEN_KEY, L"%016I64x", (unsigned long long)number);
}

static LRESULT CALLBACK on_message(HWND window, UINT message, WPARAM w, LPARAM l) {
	wchar_t key[SCREEN_KEY];
	switch (message) {
	case WM_TIMER:
		if (w == TIMER_SETTLE) {
			KillTimer(window, TIMER_SETTLE);
			tray.redraw = true;
		}
		if (w == TIMER_ACCENT) {
			KillTimer(window, TIMER_ACCENT);
			reload();
			return 0;
		}
		if (w == TIMER_ICON) {
			add_icon();
			return 0;
		}
		if (w == TIMER_NIGHT) wait_for_night();
		if (w == TIMER_MODE) KillTimer(window, TIMER_MODE);
		plan();
		return 0;
	case TRAY_ICON:
		if (l == WM_LBUTTONUP || l == WM_LBUTTONDBLCLK) clicked((UINT)l);
		else if (l == WM_RBUTTONUP) show_menu();
		else if (l == NIN_BALLOONUSERCLICK && tray.told_update) choose(MENU_UPDATE);
		return 0;
	case WM_COMMAND: choose(LOWORD(w)); return 0;
	case TRAY_RELOAD: reload(); return 0;
	case TRAY_NEXT:
		tray.settings = store_load();
		show_icon(NIM_MODIFY);
		take_hotkey();
		wait_for_night();
		key_of(w > NEXT_ACROSS ? w : 0, key);
		ask_on(RENDER_NEXT, w ? &(uint64_t){(uint64_t)l} : NULL, w == NEXT_ACROSS ? ACROSS : key);
		plan();
		return 0;
	case TRAY_ASK:
		tray.told_moved = false;
		key_of((uint64_t)l, key);
		ask_on((enum Render)w, NULL, key);
		plan();
		return 0;
	case TRAY_COPIED: tell_copied((int)w); return 0;
	case TRAY_TOLD: told((int)w, (int)l); return 0;
	case WM_HOTKEY:
		if (w == HOTKEY_NEXT) choose(MENU_NEXT);
		return 0;
	case TRAY_QUIT: quit(); return 0;
	case WM_WTSSESSION_CHANGE:
		if (w == WTS_SESSION_LOCK) tray.locked = true;
		if (w == WTS_SESSION_UNLOCK) {
			tray.locked = false;
			wait_for_night(); /* it may have been asleep */
		}
		plan();
		return 0;
	case WM_POWERBROADCAST:
		/* A timer doesn't count the time asleep. */
		if (w == PBT_APMRESUMEAUTOMATIC || w == PBT_APMRESUMESUSPEND) {
			wait_for_night();
			plan();
		}
		if (w == PBT_POWERSETTINGCHANGE) {
			const POWERBROADCAST_SETTING *setting = (const POWERBROADCAST_SETTING *)l;
			DWORD value = setting->DataLength >= sizeof(DWORD) ? *(const DWORD UNALIGNED *)setting->Data : 1;
			bool display = IsEqualGUID(&setting->PowerSetting, &DISPLAY_STATUS), now = display ? value == 0 : value != 0;
			bool *known = display ? &tray.dark : &tray.saving[IsEqualGUID(&setting->PowerSetting, &ENERGY_SAVER_STATUS)];
			if (setting->DataLength < sizeof(DWORD) || now == *known) return TRUE;
			*known = now;
			plan();
		}
		if (w == PBT_APMPOWERSTATUSCHANGE && tray.settings.battery_waits) plan();
		return TRUE;
	case WM_SETTINGCHANGE:
		if (tray.settings.tone == TONE_MATCH && l && lstrcmpiW((const wchar_t *)l, L"ImmersiveColorSet") == 0)
			SetTimer(window, TIMER_MODE, SETTLE_MS, NULL);
		/* Windows says so several times. When it takes the accent colour from the wallpaper, drawing
		 * that again could go on for ever: then only new ones take it over. */
		if (tray.settings.accent && l && lstrcmpiW((const wchar_t *)l, L"ImmersiveColorSet") == 0 &&
			!ui_accent_follows_wallpaper())
			SetTimer(window, TIMER_ACCENT, SETTLE_MS, NULL);
		return 0;
	case WM_TIMECHANGE:
		wait_for_night();
		plan();
		return 0;
	case WM_DISPLAYCHANGE:
		/* Nothing of ours to draw again before the first change. */
		if (store_last_change()) SetTimer(window, TIMER_SETTLE, SETTLE_MS, NULL);
		return 0;
	case WM_DESTROY:
		show_icon(NIM_DELETE);
		PostQuitMessage(EXIT_DONE);
		return 0;
	}
	if (message == tray.taskbar_created && message) {
		/* The taskbar has started again, or its scale has changed. */
		load_icon((HINSTANCE)GetWindowLongPtrW(window, GWLP_HINSTANCE));
		tray.icon_tries = 0;
		add_icon();
		return 0;
	}
	return DefWindowProcW(window, message, w, l);
}

/* True if there are settings to go by, once the user has been asked for them if need be. */
static bool has_settings(void) {
	if (store_exists()) return true;
	/* Whichever comes first: they're saved, with the window still open, or it's closed. */
	HANDLE waited[2] = {CreateEventW(NULL, FALSE, FALSE, SETTINGS_SAVED), NULL};
	waited[1] = start_self(L"--settings");
	if (waited[1]) {
		if (waited[0]) WaitForMultipleObjects(2, waited, FALSE, INFINITE);
		else WaitForSingleObject(waited[1], INFINITE);
		CloseHandle(waited[1]);
	}
	if (waited[0]) CloseHandle(waited[0]);
	return store_exists();
}

/* WTSRegisterSessionNotification, from a small library that's only loaded here. */
static void watch_session(void) {
	HMODULE library = LoadLibraryExW(L"wtsapi32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (!library) return;
	BOOL(WINAPI *watch)(HWND, DWORD) =
		(void *)GetProcAddress(library, "WTSRegisterSessionNotification");
	if (watch) watch(tray.window, NOTIFY_FOR_THIS_SESSION);
	FreeLibrary(library);
}

/* Whether what's on the desktop was drawn for the night, or for a dark Windows; -1 if that isn't known. */
static int drawn_for(const wchar_t *what) {
	wchar_t text[PATH_ROOM];
	store_get(L"state", what, text);
	return *text == L'1' ? 1 : *text == L'0' ? 0 : -1;
}

/* The tray that's running: its process, to wait for, and its file. NULL if it can't be told. */
static HANDLE running_tray(wchar_t path[PATH_ROOM]) {
	DWORD id = 0, length = PATH_ROOM;
	HWND window = FindWindowW(TRAY_CLASS, NULL);
	if (!window || !GetWindowThreadProcessId(window, &id)) return NULL;
	HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, id);
	if (process && QueryFullProcessImageNameW(process, 0, path, &length)) return process;
	if (process) CloseHandle(process);
	return NULL;
}

/* When Skifte is started while another file of it runs, as after a new version was downloaded: true if
 * the user wants this one, and that one has ended. */
static bool takes_over(void) {
	wchar_t mine[PATH_ROOM], other[PATH_ROOM], text[PATH_ROOM + 256];
	DWORD length = GetModuleFileNameW(NULL, mine, PATH_ROOM);
	HANDLE process = running_tray(other);
	if (!process) return false;
	bool wanted = false;
	if (length && length < PATH_ROOM && !install_is_same_path(mine, other)) {
		_snwprintf(text, ARRAYSIZE(text), L"Skifte is already running from another file:\n\n%ls\n\nSwitch to this one (Skifte "
			L"%hs)? Your settings and favourites are kept.", other, APP_VERSION);
		text[ARRAYSIZE(text) - 1] = 0;
		wanted = MessageBoxW(NULL, text, APP_TITLE, MB_YESNO | MB_ICONQUESTION | MB_SETFOREGROUND) == IDYES;
	}
	if (wanted) {
		HWND window = FindWindowW(TRAY_CLASS, NULL);
		if (window) PostMessageW(window, TRAY_QUIT, 0, 0);
		wanted = WaitForSingleObject(process, 20000) == WAIT_OBJECT_0;
	}
	CloseHandle(process);
	return wanted;
}

/* Which virtual desktop is shown may have changed. */
static void desktop_switched(void) {
	BYTE now[sizeof tray.desktop] = {0};
	DWORD size = sizeof now;
	RegNotifyChangeKeyValue(tray.desktops, FALSE, REG_NOTIFY_CHANGE_LAST_SET, tray.switched, TRUE);
	if (RegGetValueW(tray.desktops, NULL, L"CurrentVirtualDesktop", RRF_RT_REG_BINARY, NULL, now, &size) != ERROR_SUCCESS ||
		memcmp(now, tray.desktop, sizeof now) == 0)
		return;
	memcpy(tray.desktop, now, sizeof now);
	if (store_last_change()) start_and_forget(L"--same-desktop");
}

int tray_run(HINSTANCE instance, bool by_hand) {
	HANDLE only = CreateMutexW(NULL, TRUE, L"Local\\SkifteTray");
	DWORD error = GetLastError();
	if ((!only || error == ERROR_ALREADY_EXISTS) && by_hand && takes_over()) {
		if (only) CloseHandle(only);
		only = CreateMutexW(NULL, TRUE, L"Local\\SkifteTray");
		error = GetLastError();
	}
	/* Denied: it runs as an administrator, and this doesn't. */
	if (!only && error != ERROR_ACCESS_DENIED) return EXIT_FAILED;
	if (!only || error == ERROR_ALREADY_EXISTS) {
		start_and_forget(L"--settings");
		return EXIT_DONE;
	}
	if (!has_settings()) return EXIT_DONE;
	install_refresh();
	store_note_kinds();
	tray.settings = store_load();
	tray.night = drawn_for(L"night");
	tray.mode = drawn_for(L"mode");
	load_icon(instance);
	tray.taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
	WNDCLASSW kind = {.lpfnWndProc = on_message, .hInstance = instance, .lpszClassName = TRAY_CLASS};
	RegisterClassW(&kind);
	/* A window like any other but never shown: one made only for messages isn't told when the
	 * taskbar starts again or the monitors change. */
	tray.window = CreateWindowExW(WS_EX_TOOLWINDOW, TRAY_CLASS, APP_TITLE, WS_POPUP, 0, 0, 0, 0, NULL,
		NULL, instance, NULL);
	if (!tray.window) return EXIT_FAILED;
	watch_session();
	/* Or a tray run as an administrator wouldn't hear of the taskbar starting again. */
	ChangeWindowMessageFilterEx(tray.window, tray.taskbar_created, MSGFLT_ALLOW, NULL);
	RegisterSuspendResumeNotification(tray.window, DEVICE_NOTIFY_WINDOW_HANDLE);
	RegisterPowerSettingNotification(tray.window, &DISPLAY_STATUS, DEVICE_NOTIFY_WINDOW_HANDLE);
	/* A Windows that knows only one of these says nothing of the other. */
	RegisterPowerSettingNotification(tray.window, &BATTERY_SAVER_STATUS, DEVICE_NOTIFY_WINDOW_HANDLE);
	RegisterPowerSettingNotification(tray.window, &ENERGY_SAVER_STATUS, DEVICE_NOTIFY_WINDOW_HANDLE);
	add_icon();
	if (by_hand) tell(L"Skifte is running", L"Click the icon for the next wallpaper. Right-click for more.");
	take_hotkey();
	wait_for_night();
	plan();
	for (;;) {
		MSG message;
		while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
			if (message.message == WM_QUIT) return (int)message.wParam;
			DispatchMessageW(&message);
		}
		HANDLE waited[2];
		DWORD wait = INFINITE, count = tray.drawing ? 1 : 0, all = count;
		if (count) waited[0] = tray.drawing;
		if (tray.desktops) waited[all++] = tray.switched;
		if (count) {
			ULONGLONG spent = awake_ms() - tray.started;
			wait = spent < RENDER_MOST_MS ? (DWORD)(RENDER_MOST_MS - spent) : 0;
		}
		DWORD why = MsgWaitForMultipleObjectsEx(all, waited, wait, QS_ALLINPUT,
			MWMO_INPUTAVAILABLE);
		if (count && why == WAIT_TIMEOUT) TerminateProcess(tray.drawing, EXIT_FAILED);
		if (count && (why == WAIT_OBJECT_0 || why == WAIT_TIMEOUT)) finish_drawing();
		else if (tray.desktops && why == WAIT_OBJECT_0 + count) desktop_switched();
	}
}
