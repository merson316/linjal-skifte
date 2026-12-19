/* The part that's always running. It holds an icon, its settings and one timer; whatever
 * takes memory is done by starting the program again, which gives it all back at the end. */
#include "tray.h"

#include <shellapi.h>
#include <wtsapi32.h>

#include <stdio.h>

#include "core/schedule.h"
#include "desktop.h"
#include "install.h"
#include "store.h"

#define TRAY_ICON (WM_APP + 4)
#define RENDER_MOST_MS 60000 /* then it's taken to have hung */
#define SETTLE_MS 2000       /* for a change of monitors to be over */

enum { TIMER_CHANGE = 1, TIMER_SETTLE };
enum { MENU_NEXT = 1, MENU_PAUSE, MENU_SETTINGS, MENU_QUIT };

static struct {
	HWND window;
	HICON icon;
	UINT taskbar_created;
	Settings settings;
	bool locked;
	HANDLE drawing;    /* the process that's drawing, if there's one */
	ULONGLONG started; /* when it was started */
	bool redraw;       /* the monitors changed, so the same patterns are to be drawn to fit */
} tray;

HANDLE start_self(const wchar_t *words) {
	wchar_t path[PATH_ROOM], line[PATH_ROOM + 64];
	DWORD length = GetModuleFileNameW(NULL, path, PATH_ROOM);
	if (length == 0 || length >= PATH_ROOM) return NULL;
	if (_snwprintf(line, ARRAYSIZE(line), L"\"%ls\" %ls", path, words) < 0) return NULL;
	STARTUPINFOW start = {.cb = sizeof start};
	PROCESS_INFORMATION made;
	if (!CreateProcessW(path, line, NULL, NULL, FALSE, 0, NULL, NULL, &start, &made)) return NULL;
	CloseHandle(made.hThread);
	return made.hProcess;
}

static void show_icon(DWORD action) {
	NOTIFYICONDATAW data = {.cbSize = sizeof data, .hWnd = tray.window, .uID = 1,
		.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP, .uCallbackMessage = TRAY_ICON,
		.hIcon = tray.icon};
	lstrcpynW(data.szTip, tray.settings.paused ? APP_NAME L" (paused)" : APP_NAME,
		ARRAYSIZE(data.szTip));
	Shell_NotifyIconW(action, &data);
}

static void render(bool same) {
	if (tray.drawing) return;
	tray.drawing = start_self(same ? L"--render same" : L"--render next");
	tray.started = GetTickCount64();
	/* Failed or not, the next try is an interval away. */
	if (!same) store_set_last_change(store_now());
}

/* Works out what's next, after anything that could change it. */
static void plan(void) {
	KillTimer(tray.window, TIMER_CHANGE);
	if (tray.redraw && !tray.drawing && !tray.locked) {
		/* A game may have changed the monitors itself: not while it's running. */
		if (desktop_is_busy()) {
			SetCoalescableTimer(tray.window, TIMER_CHANGE, 60000, NULL, 1000);
			return;
		}
		tray.redraw = false;
		render(true);
	}
	int64_t now = store_now(), last = store_last_change(), anchor = schedule_anchor(last, now);
	if (anchor != last) store_set_last_change(anchor);
	Moment moment = {.last_change = anchor, .now = now,
		.minutes = tray.settings.wallpaper_minutes, .paused = tray.settings.paused,
		.locked = tray.locked, .drawing = tray.drawing != NULL};
	Plan next = schedule_plan(&moment);
	if (next.draw && desktop_is_busy()) {
		moment.busy = true;
		next = schedule_plan(&moment);
	}
	if (next.draw) {
		render(false);
	} else if (next.wait_seconds >= 0) {
		/* Windows may be a little late with it, and wake once for several programs. */
		UINT late = next.wait_seconds >= 600 ? 30000 : 1000;
		SetCoalescableTimer(tray.window, TIMER_CHANGE, (UINT)next.wait_seconds * 1000, NULL, late);
	}
}

static void finish_drawing(void) {
	CloseHandle(tray.drawing);
	tray.drawing = NULL;
	plan();
}

static void open_settings(void) {
	HANDLE process = start_self(L"--settings");
	if (process) CloseHandle(process);
}

static void show_menu(void) {
	POINT at;
	GetCursorPos(&at);
	HMENU menu = CreatePopupMenu();
	AppendMenuW(menu, MF_STRING, MENU_NEXT, L"&Next wallpaper");
	AppendMenuW(menu, MF_STRING, MENU_PAUSE, tray.settings.paused ? L"&Resume" : L"&Pause");
	AppendMenuW(menu, MF_STRING, MENU_SETTINGS, L"&Settings...");
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	AppendMenuW(menu, MF_STRING, MENU_QUIT, L"&Quit");
	SetMenuDefaultItem(menu, MENU_NEXT, FALSE);
	/* Without the first the menu wouldn't close on a click elsewhere, nor without the last. */
	SetForegroundWindow(tray.window);
	TrackPopupMenu(menu, TPM_RIGHTBUTTON, at.x, at.y, 0, tray.window, NULL);
	PostMessageW(tray.window, WM_NULL, 0, 0);
	DestroyMenu(menu);
}

static void quit(void) {
	/* Let a picture be finished first, or it could be set after Remove has put the old one back. */
	if (tray.drawing) WaitForSingleObject(tray.drawing, 10000);
	DestroyWindow(tray.window);
}

static void choose(int item) {
	switch (item) {
	case MENU_NEXT: render(false); break;
	case MENU_PAUSE:
		tray.settings = store_load();
		tray.settings.paused = !tray.settings.paused;
		store_save(&tray.settings);
		show_icon(NIM_MODIFY);
		break;
	case MENU_SETTINGS: open_settings(); break;
	case MENU_QUIT: quit(); return;
	}
	plan();
}

static LRESULT CALLBACK on_message(HWND window, UINT message, WPARAM w, LPARAM l) {
	switch (message) {
	case WM_TIMER:
		if (w == TIMER_SETTLE) {
			KillTimer(window, TIMER_SETTLE);
			tray.redraw = true;
		}
		plan();
		return 0;
	case TRAY_ICON:
		if (l == WM_LBUTTONDBLCLK) choose(MENU_NEXT);
		else if (l == WM_RBUTTONUP) show_menu();
		return 0;
	case WM_COMMAND: choose(LOWORD(w)); return 0;
	case TRAY_RELOAD:
		tray.settings = store_load();
		show_icon(NIM_MODIFY);
		plan();
		return 0;
	case TRAY_NEXT: choose(MENU_NEXT); return 0;
	case TRAY_QUIT: quit(); return 0;
	case WM_WTSSESSION_CHANGE:
		if (w == WTS_SESSION_LOCK) tray.locked = true;
		if (w == WTS_SESSION_UNLOCK) tray.locked = false;
		plan();
		return 0;
	case WM_POWERBROADCAST:
		/* A timer doesn't count the time asleep. */
		if (w == PBT_APMRESUMEAUTOMATIC) plan();
		return TRUE;
	case WM_TIMECHANGE: plan(); return 0;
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
		show_icon(NIM_ADD);
		return 0;
	}
	return DefWindowProcW(window, message, w, l);
}

/* True if there are settings to go by, once the user has been asked for them if need be. */
static bool has_settings(void) {
	if (store_exists()) return true;
	HANDLE dialog = start_self(L"--settings");
	if (!dialog) return false;
	WaitForSingleObject(dialog, INFINITE);
	CloseHandle(dialog);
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

int tray_run(HINSTANCE instance) {
	HANDLE only = CreateMutexW(NULL, TRUE, L"Local\\SkifteTray");
	if (!only) return EXIT_FAILED;
	if (GetLastError() == ERROR_ALREADY_EXISTS) {
		open_settings();
		return EXIT_DONE;
	}
	if (!has_settings()) return EXIT_DONE;
	install_refresh();
	tray.settings = store_load();
	tray.icon = LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
		GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
	tray.taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
	WNDCLASSW kind = {.lpfnWndProc = on_message, .hInstance = instance, .lpszClassName = TRAY_CLASS};
	RegisterClassW(&kind);
	/* A window like any other but never shown: one made only for messages isn't told when the
	 * taskbar starts again or the monitors change. */
	tray.window = CreateWindowExW(WS_EX_TOOLWINDOW, TRAY_CLASS, APP_NAME, WS_POPUP, 0, 0, 0, 0, NULL,
		NULL, instance, NULL);
	if (!tray.window) return EXIT_FAILED;
	watch_session();
	show_icon(NIM_ADD);
	plan();
	for (;;) {
		MSG message;
		while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) {
			if (message.message == WM_QUIT) return (int)message.wParam;
			DispatchMessageW(&message);
		}
		DWORD wait = INFINITE, count = tray.drawing ? 1 : 0;
		if (count) {
			ULONGLONG spent = GetTickCount64() - tray.started;
			wait = spent < RENDER_MOST_MS ? (DWORD)(RENDER_MOST_MS - spent) : 0;
		}
		DWORD why = MsgWaitForMultipleObjectsEx(count, &tray.drawing, wait, QS_ALLINPUT,
			MWMO_INPUTAVAILABLE);
		if (count && why == WAIT_TIMEOUT) TerminateProcess(tray.drawing, EXIT_FAILED);
		if (count && (why == WAIT_OBJECT_0 || why == WAIT_TIMEOUT)) finish_drawing();
	}
}
