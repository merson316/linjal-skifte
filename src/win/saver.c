/* A still pattern on each monitor, fading to another now and then. Between fades nothing runs. */
#include "saver.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "core/worth.h"
#include "core/raster.h"
#include "store.h"

#define SAVER_CLASS L"SkifteSaver"
#define DRAWN (WM_APP + 1) /* the next pictures are ready */
#define MOST_SCREENS 16
#define FRAME_MS 33
#define GRACE_MS 500 /* in which the mouse may still be settling */
#define MOUSE_SLACK 10

enum { TIMER_NEXT = 1, TIMER_FADE };

typedef struct {
	HDC dc;
	HBITMAP bitmap;
	uint8_t *pixels;
} Picture;

typedef struct {
	HWND window;
	int w, h, x, y; /* on the desktop */
	Picture shown, next;
	uint64_t shown_seed, next_seed;
	Recent recent;
} Display;

static struct {
	HINSTANCE instance;
	bool preview, drawing, fading, was_active, dark;
	Settings settings;
	Display screens[MOST_SCREENS];
	int count;
	ULONGLONG started, fade_start;
	double faded; /* how far the fade has come, 0 to 1 */
	POINT mouse;
	BOOL(WINAPI *blend)(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION);
} saver;

static void drop(Picture *picture) {
	if (picture->dc) DeleteDC(picture->dc);
	if (picture->bitmap) DeleteObject(picture->bitmap);
	*picture = (Picture){0};
}

static bool make(Picture *picture, int w, int h) {
	BITMAPINFO info = {.bmiHeader = {.biSize = sizeof info.bmiHeader, .biWidth = w, .biHeight = -h,
		.biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB}};
	void *pixels = NULL;
	picture->dc = CreateCompatibleDC(NULL);
	picture->bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
	picture->pixels = pixels;
	if (!picture->dc || !picture->bitmap) {
		drop(picture);
		return false;
	}
	SelectObject(picture->dc, picture->bitmap);
	return true;
}

#define WHOLE_MOST (16384 * 8640) /* pixels of a picture across all monitors */

static Look look_now(void) {
	SYSTEMTIME now;
	GetLocalTime(&now);
	return look_at(&saver.settings, now.wHour * 60 + now.wMinute);
}

/* A new one of this size for a screen, unlike what the screen has had and `others`, which has room for
 * that as well. */
static uint64_t choose(Display *screen, uint64_t *others, int count, int w, int h) {
	const Settings *s = &saver.settings;
	const Recent *recent = &screen->recent;
	uint64_t seed = 0;
	memcpy(&others[count], recent->seeds, sizeof recent->seeds);
	if (!store_bring_back(s, others, count + recent->count, recent->count ? recent->seeds : NULL, &seed))
		settings_pick_good(s, store_new_seed(), others, count + recent->count, w, h, &seed);
	recent_add(&screen->recent, seed);
	return seed;
}

/* One picture for all screens, each of which gets its part. False if it's too large. */
static bool draw_across(void) {
	int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;
	for (int i = 0; i < saver.count; i++) {
		const Display *screen = &saver.screens[i];
		if (screen->x < left) left = screen->x;
		if (screen->y < top) top = screen->y;
		if (screen->x + screen->w > right) right = screen->x + screen->w;
		if (screen->y + screen->h > bottom) bottom = screen->y + screen->h;
	}
	int w = right - left, h = bottom - top;
	if (w > RASTER_MOST || h > RASTER_MOST || (int64_t)w * h > WHOLE_MOST) return false;
	uint8_t *pixels = malloc((size_t)w * h * 4);
	if (!pixels) return false;
	uint64_t others[MOST_SCREENS + RECENT_COUNT], seed = choose(&saver.screens[0], others, 0, w, h);
	Look look = look_now();
	Pattern pattern = store_pick(&saver.settings, seed, &seed);
	look_colors(&pattern, &look);
	bool drawn = draw_pattern_sized(&pattern, saver.settings.look.size, w, h, pixels);
	for (int i = 0; drawn && i < saver.count; i++) {
		Display *screen = &saver.screens[i];
		if (!make(&screen->next, screen->w, screen->h)) continue;
		screen->next_seed = seed_is_link(seed) ? seed : seed_exact(seed, pattern.set);
		for (int row = 0; row < screen->h; row++)
			memcpy(&screen->next.pixels[(size_t)row * screen->w * 4],
				&pixels[((size_t)(screen->y - top + row) * w + (size_t)(screen->x - left)) * 4], (size_t)screen->w * 4);
	}
	free(pixels);
	return drawn;
}

static DWORD WINAPI draw_next(void *unused) {
	(void)unused;
	const Settings *s = &saver.settings;
	uint64_t others[MOST_SCREENS + RECENT_COUNT], seed = 0;
	bool across = s->saver_span && saver.count > 1 && draw_across();
	for (int i = 0; i < saver.count && !across; i++) {
		Display *screen = &saver.screens[i];
		/* Unlike what the screens before it are getting, and what it had itself. */
		if (i == 0 || !s->one_for_all) seed = choose(screen, others, i, screen->w, screen->h);
		others[i] = seed;
		if (!make(&screen->next, screen->w, screen->h)) continue;
		Look look = look_now();
		Pattern pattern = store_pick(s, seed, &seed);
		look_colors(&pattern, &look);
		screen->next_seed = seed_is_link(seed) ? seed : seed_exact(seed, pattern.set);
		if (!draw_pattern_sized(&pattern, s->look.size, screen->w, screen->h, screen->next.pixels)) drop(&screen->next);
	}
	PostMessageW(saver.screens[0].window, DRAWN, 0, 0);
	return 0;
}

static void start_drawing(void) {
	if (saver.drawing || saver.fading || saver.dark) return;
	HANDLE thread = CreateThread(NULL, 0, draw_next, NULL, CREATE_SUSPENDED, NULL);
	if (!thread) return;
	saver.drawing = true;
	SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
	ResumeThread(thread);
	CloseHandle(thread);
}

static void wait_for_next(void) {
	SetTimer(saver.screens[0].window, TIMER_NEXT, (UINT)saver.settings.saver_seconds * 1000, NULL);
}

static void show(const Display *screen, const Picture *picture) {
	HDC dc = GetDC(screen->window);
	BitBlt(dc, 0, 0, screen->w, screen->h, picture->dc, 0, 0, SRCCOPY);
	ReleaseDC(screen->window, dc);
}

/* Lays the next pictures over what's on the screens, as much more as the time since the last
 * frame calls for; that takes no third picture to mix the two in. */
static void fade(void) {
	double at = saver.settings.fade_ms > 0 ?
		(double)(GetTickCount64() - saver.fade_start) / saver.settings.fade_ms : 1;
	bool done = at >= 1 || !saver.blend;
	BYTE share = done ? 255 : (BYTE)(255 * (at - saver.faded) / (1 - saver.faded));
	/* With less, colours that are close would be rounded to no change at all. */
	if (!done && share < 8) return;
	saver.faded += (1 - saver.faded) * share / 255;
	for (int i = 0; i < saver.count; i++) {
		Display *screen = &saver.screens[i];
		if (!screen->next.dc) continue;
		if (done) {
			show(screen, &screen->next);
			drop(&screen->shown);
			screen->shown = screen->next;
			screen->shown_seed = screen->next_seed;
			screen->next = (Picture){0};
			continue;
		}
		HDC dc = GetDC(screen->window);
		saver.blend(dc, 0, 0, screen->w, screen->h, screen->next.dc, 0, 0, screen->w, screen->h,
			(BLENDFUNCTION){AC_SRC_OVER, 0, share, 0});
		ReleaseDC(screen->window, dc);
	}
	if (!done) return;
	saver.fading = false;
	KillTimer(saver.screens[0].window, TIMER_FADE);
	wait_for_next();
}

static void start_fade(void) {
	saver.drawing = false;
	saver.fading = true;
	saver.faded = 0;
	saver.fade_start = GetTickCount64();
	SetTimer(saver.screens[0].window, TIMER_FADE, FRAME_MS, NULL);
}

static void paint(HWND window) {
	PAINTSTRUCT paint;
	HDC dc = BeginPaint(window, &paint);
	for (int i = 0; i < saver.count; i++) {
		const Display *screen = &saver.screens[i];
		if (screen->window != window) continue;
		if (screen->shown.dc) BitBlt(dc, 0, 0, screen->w, screen->h, screen->shown.dc, 0, 0, SRCCOPY);
		else FillRect(dc, &paint.rcPaint, GetStockObject(BLACK_BRUSH));
	}
	EndPaint(window, &paint);
}

static bool mouse_moved(void) {
	POINT at;
	GetCursorPos(&at);
	if (GetTickCount64() - saver.started < GRACE_MS) {
		saver.mouse = at;
		return false;
	}
	return abs(at.x - saver.mouse.x) > MOUSE_SLACK || abs(at.y - saver.mouse.y) > MOUSE_SLACK;
}

/* Whether a message means that somebody is there. */
static bool is_touch(UINT message, WPARAM w) {
	switch (message) {
	case WM_KEYDOWN:
	case WM_SYSKEYDOWN:
	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
	case WM_MBUTTONDOWN:
	case WM_XBUTTONDOWN:
	case WM_MOUSEWHEEL:
	case WM_MOUSEHWHEEL:
	case WM_CLOSE: return true;
	case WM_MOUSEMOVE: return mouse_moved();
	case WM_ACTIVATEAPP:
		/* Something else has come to the front. */
		if (w) saver.was_active = true;
		return !w && saver.was_active;
	}
	return false;
}

static LRESULT CALLBACK on_message(HWND window, UINT message, WPARAM w, LPARAM l) {
	if (!saver.preview && is_touch(message, w)) {
		PostQuitMessage(EXIT_DONE);
		return 0;
	}
	switch (message) {
	case WM_TIMER:
		if (w == TIMER_FADE) {
			fade();
		} else {
			KillTimer(window, TIMER_NEXT);
			start_drawing();
		}
		return 0;
	case DRAWN: start_fade(); return 0;
	case WM_PAINT: paint(window); return 0;
	case WM_ERASEBKGND: return 1;
	case WM_SETCURSOR:
		if (saver.preview) break;
		SetCursor(NULL);
		return TRUE;
	case WM_SYSCOMMAND:
		if ((w & 0xfff0) == SC_SCREENSAVE) return 0; /* it's running already */
		break;
	case WM_POWERBROADCAST:
		/* With the monitors off there's nobody to draw for. */
		if (w == PBT_POWERSETTINGCHANGE) {
			saver.dark = ((POWERBROADCAST_SETTING *)l)->Data[0] == 0;
			if (!saver.dark) start_drawing();
		}
		return TRUE;
	case WM_DESTROY: PostQuitMessage(EXIT_DONE); return 0;
	}
	return DefWindowProcW(window, message, w, l);
}

static void add_screen(HWND parent, RECT place) {
	int w = place.right - place.left, h = place.bottom - place.top;
	if (saver.count == MOST_SCREENS || w < 1 || h < 1) return;
	HWND window = CreateWindowExW(parent ? 0 : WS_EX_TOPMOST | WS_EX_TOOLWINDOW, SAVER_CLASS,
		APP_TITLE, (parent ? WS_CHILD : WS_POPUP) | WS_VISIBLE, place.left, place.top, w, h, parent,
		NULL, saver.instance, NULL);
	if (window) saver.screens[saver.count++] = (Display){.window = window, .w = w, .h = h, .x = place.left, .y = place.top};
}

static BOOL CALLBACK add_monitor(HMONITOR monitor, HDC dc, RECT *place, LPARAM unused) {
	(void)monitor, (void)dc, (void)unused;
	add_screen(NULL, *place);
	return TRUE;
}

/* GUID_CONSOLE_DISPLAY_STATE */
static const GUID DISPLAY_STATE = {0x6fe69556, 0x704a, 0x47a0,
	{0x8f, 0x24, 0xc2, 0x8d, 0x93, 0x6f, 0xda, 0x47}};

int saver_run(HINSTANCE instance, HWND preview) {
	saver.instance = instance;
	saver.preview = preview != NULL;
	saver.settings = store_load();
	saver.started = GetTickCount64();
	GetCursorPos(&saver.mouse);
	HMODULE library = LoadLibraryExW(L"msimg32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (library) saver.blend = (void *)GetProcAddress(library, "AlphaBlend");
	WNDCLASSW kind = {.lpfnWndProc = on_message, .hInstance = instance, .lpszClassName = SAVER_CLASS};
	RegisterClassW(&kind);
	if (preview) {
		RECT place;
		GetClientRect(preview, &place);
		add_screen(preview, place);
	} else {
		EnumDisplayMonitors(NULL, NULL, add_monitor, 0);
	}
	if (saver.count == 0) return EXIT_FAILED;
	if (!preview) {
		SetForegroundWindow(saver.screens[0].window);
		RegisterPowerSettingNotification(saver.screens[0].window, &DISPLAY_STATE,
			DEVICE_NOTIFY_WINDOW_HANDLE);
	}
	start_drawing();
	MSG message;
	while (GetMessageW(&message, NULL, 0, 0) > 0) DispatchMessageW(&message);
	/* For the gallery, as nothing can be kept from here. */
	uint64_t shown[MOST_SCREENS];
	int count = 0;
	for (int i = 0; i < saver.count; i++)
		if (saver.screens[i].shown.dc) shown[count++] = saver.screens[i].shown_seed;
	if (count && !preview) store_set_saver_shown(shown, count);
	return EXIT_DONE;
}
