#define COBJMACROS
#include "lock.h"

#include <initguid.h>

#include "com.h"

#include <asyncinfo.h>
#include <inspectable.h>
#include <objidl.h>
#include <winstring.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "core/worth.h"
#include "core/raster.h"
#include "desktop.h"
#include "png.h"
#include "store.h"

static const wchar_t SECTION[] = L"lock-screen"; /* in state.ini */
static const wchar_t BEFORE[] = L"lock-before.img", DRAWN[] = L"lock.png";
#define WAIT_MOST_MS 20000
/* What's kept as shown while a picture is being set, and when Windows won't say what it made of it:
 * it's to be taken for one of ours. */
#define OURS L"?"

/* --- Windows' own class for it, which these headers don't have --- */

typedef struct LockScreen LockScreen;
struct LockScreen {
	const struct {
		HRESULT(STDMETHODCALLTYPE *QueryInterface)(LockScreen *, REFIID, void **);
		ULONG(STDMETHODCALLTYPE *AddRef)(LockScreen *);
		ULONG(STDMETHODCALLTYPE *Release)(LockScreen *);
		HRESULT(STDMETHODCALLTYPE *GetIids)(LockScreen *, ULONG *, IID **);
		HRESULT(STDMETHODCALLTYPE *GetRuntimeClassName)(LockScreen *, HSTRING *);
		HRESULT(STDMETHODCALLTYPE *GetTrustLevel)(LockScreen *, TrustLevel *);
		HRESULT(STDMETHODCALLTYPE *OriginalImageFile)(LockScreen *, IUnknown **);
		HRESULT(STDMETHODCALLTYPE *GetImageStream)(LockScreen *, IUnknown **);
		HRESULT(STDMETHODCALLTYPE *SetImageFileAsync)(LockScreen *, IUnknown *, IUnknown **);
		HRESULT(STDMETHODCALLTYPE *SetImageStreamAsync)(LockScreen *, IUnknown *, IUnknown **);
	} *lpVtbl;
};

/* ILockScreenStatics and IRandomAccessStream */
static const GUID LOCK_SCREEN = {0x3ee9d3ad, 0xb607, 0x40ae,
	{0xb4, 0x26, 0x76, 0x31, 0xd9, 0x82, 0x12, 0x69}};
static const GUID RANDOM_STREAM = {0x905a0fe1, 0xbc53, 0x11df,
	{0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda}};

static void *from_library(const wchar_t *library, const char *name) {
	HMODULE module = LoadLibraryExW(library, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	return module ? (void *)GetProcAddress(module, name) : NULL;
}

static LockScreen *open_lock_screen(void) {
	static const wchar_t name[] = L"Windows.System.UserProfile.LockScreen";
	HRESULT(WINAPI *as_string)(PCWSTR, UINT32, HSTRING_HEADER *, HSTRING *) =
		from_library(L"combase.dll", "WindowsCreateStringReference");
	HRESULT(WINAPI *find)(HSTRING, REFIID, void **) = from_library(L"combase.dll", "RoGetActivationFactory");
	HSTRING_HEADER header;
	HSTRING string;
	void *found = NULL;
	if (!as_string || !find || FAILED(as_string(name, ARRAYSIZE(name) - 1, &header, &string)) ||
		FAILED(find(string, &LOCK_SCREEN, &found)))
		return NULL;
	return found;
}

/* Waits until Windows has done what was begun. */
static bool finish(IUnknown *begun) {
	IAsyncInfo *info = NULL;
	if (FAILED(IUnknown_QueryInterface(begun, &IID_IAsyncInfo, (void **)&info))) return false;
	AsyncStatus status = Started;
	ULONGLONG start = GetTickCount64();
	while (SUCCEEDED(IAsyncInfo_get_Status(info, &status)) && status == Started &&
		GetTickCount64() - start < WAIT_MOST_MS) {
		MSG message;
		MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
		while (PeekMessageW(&message, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
	}
	IAsyncInfo_Release(info);
	return status == Completed;
}

static bool set_picture(LockScreen *screen, const wchar_t *path) {
	HRESULT(WINAPI *open)(PCWSTR, DWORD, REFIID, void **) =
		from_library(L"shcore.dll", "CreateRandomAccessStreamOnFile");
	IUnknown *stream = NULL, *begun = NULL;
	if (!open || FAILED(open(path, GENERIC_READ, &RANDOM_STREAM, (void **)&stream))) return false;
	bool done = SUCCEEDED(screen->lpVtbl->SetImageStreamAsync(screen, stream, &begun)) && begun &&
		finish(begun);
	if (begun) IUnknown_Release(begun);
	IUnknown_Release(stream);
	return done;
}

/* What the lock screen shows now, as a file's bytes. Free it. NULL if Windows won't say. */
static uint8_t *picture_now(LockScreen *screen, DWORD *size) {
	enum { MOST = 100 << 20 };
	HRESULT(WINAPI *as_stream)(IUnknown *, REFIID, void **) =
		from_library(L"shcore.dll", "CreateStreamOverRandomAccessStream");
	IUnknown *source = NULL;
	IStream *stream = NULL;
	STATSTG about;
	uint8_t *data = NULL;
	*size = 0;
	if (as_stream && SUCCEEDED(screen->lpVtbl->GetImageStream(screen, &source)) && source &&
		SUCCEEDED(as_stream(source, &IID_IStream, (void **)&stream)) &&
		SUCCEEDED(IStream_Stat(stream, &about, STATFLAG_NONAME)) && about.cbSize.QuadPart > 0 &&
		about.cbSize.QuadPart < MOST)
		data = malloc((size_t)about.cbSize.QuadPart);
	for (ULONG got = 1; data && got && *size < about.cbSize.QuadPart; *size += got) {
		got = 0;
		if (FAILED(IStream_Read(stream, data + *size, (ULONG)about.cbSize.QuadPart - *size, &got))) got = 0;
	}
	if (stream) IStream_Release(stream);
	if (source) IUnknown_Release(source);
	if (*size) return data;
	free(data);
	return NULL;
}

/* --- What's kept --- */

/* A number that tells the picture there now from others; empty if Windows won't say. */
static void mark_now(LockScreen *screen, wchar_t mark[PATH_ROOM]) {
	DWORD size;
	uint8_t *data = picture_now(screen, &size);
	uint64_t hash = 14695981039346656037u;
	for (DWORD i = 0; i < size; i++) hash = (hash ^ data[i]) * 1099511628211u;
	mark[0] = 0;
	if (data) _snwprintf(mark, PATH_ROOM, L"%016I64x", (unsigned long long)hash);
	free(data);
}

static bool is_kept(const wchar_t *name) {
	wchar_t value[PATH_ROOM];
	store_get(SECTION, name, value);
	return value[0] != 0;
}

static bool spotlight_is_on(void) {
	DWORD on = 0, size = sizeof on;
	RegGetValueW(HKEY_CURRENT_USER,
		L"Software\\Microsoft\\Windows\\CurrentVersion\\ContentDeliveryManager",
		L"RotatingLockScreenEnabled", RRF_RT_REG_DWORD, NULL, &on, &size);
	return on != 0;
}

static bool backup(LockScreen *screen) {
	wchar_t path[PATH_ROOM], shown[PATH_ROOM], now[PATH_ROOM];
	if (is_kept(L"kept")) {
		/* Unless the user has chosen another since: then it's that which is to come back. */
		store_get(SECTION, L"shown", shown);
		if (!*shown || wcscmp(shown, OURS) == 0) return true;
		mark_now(screen, now);
		if (!*now || wcscmp(shown, now) == 0) return true;
		store_set(SECTION, L"spotlight", NULL);
	}
	DWORD size, written = 0;
	uint8_t *data = picture_now(screen, &size);
	/* Without it there'd be nothing to put back, so the lock screen is left alone. */
	if (!data || !store_path(BEFORE, path)) return false;
	HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	bool done = file != INVALID_HANDLE_VALUE && WriteFile(file, data, size, &written, NULL) && written == size;
	if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
	free(data);
	return done && (!spotlight_is_on() || store_set(SECTION, L"spotlight", L"1")) &&
		store_set(SECTION, L"kept", L"1");
}

/* One process at a time, or a picture could be set after the old one was put back. */
static HANDLE take_turn(void) {
	HANDLE turn = CreateMutexW(NULL, FALSE, L"Local\\SkifteLockScreen");
	if (!turn) return NULL;
	DWORD waited = WaitForSingleObject(turn, 2 * WAIT_MOST_MS);
	if (waited == WAIT_OBJECT_0 || waited == WAIT_ABANDONED) return turn;
	CloseHandle(turn);
	return NULL;
}

static void end_turn(HANDLE turn) {
	ReleaseMutex(turn);
	CloseHandle(turn);
}

/* --- */

static Look look_now(const Settings *settings) {
	SYSTEMTIME now;
	GetLocalTime(&now);
	return look_at(settings, now.wHour * 60 + now.wMinute);
}

static void look_text(const Look *look, wchar_t text[PATH_ROOM]) {
	_snwprintf(text, PATH_ROOM, L"%d %d %d", look->size, look->brightness, look->strength);
}

/* Whether it shows the last that was drawn for it, and not as it's to look now. */
static bool looks_older(LockScreen *screen, const Settings *settings) {
	wchar_t shown[PATH_ROOM], now[PATH_ROOM], drawn[PATH_ROOM];
	store_get(SECTION, L"look", drawn);
	Look look = look_now(settings);
	look_text(&look, now);
	if (!*drawn || wcscmp(drawn, now) == 0) return false;
	store_get(SECTION, L"shown", shown);
	if (!*shown || wcscmp(shown, OURS) == 0) return *shown != 0;
	mark_now(screen, now);
	return wcscmp(shown, now) == 0;
}

/* The pattern to show, and its seed as text; `again` for the one there is. */
static Pattern choose(Settings *settings, bool again, int w, int h, wchar_t kept[PATH_ROOM]) {
	uint64_t others[2], seed, last = 0;
	bool same = !again && settings->lock_screen == LOCK_SAME && desktop_main_seed(&seed, settings->accent_colors);
	/* Or else unlike the desktop, and unlike the last one here. */
	int count = store_any_seed(&others[0]);
	wchar_t text[PATH_ROOM];
	store_get(SECTION, L"seed", text);
	if (*text) others[count++] = last = seed_kept(_wcstoui64(text, NULL, 10));
	Pattern pattern;
	if (same) pattern = store_pick(settings, seed, &seed);
	else if (again && *text) pattern = store_pick(settings, last, &seed);
	else if (store_bring_back(settings, others, count, *text ? &last : NULL, &seed)) pattern = store_pick(settings, seed, &seed);
	else pattern = settings_pick_good(settings, store_new_seed(), others, count, w, h, &seed);
	/* Exact, so that it's the same if it's drawn again. */
	_snwprintf(kept, PATH_ROOM, L"%I64u", (unsigned long long)seed_kept(seed_is_link(seed) ? seed : seed_exact(seed, pattern.set)));
	return pattern;
}

/* Whether what's to be shown is there already, and as it's to look. */
static bool is_shown(LockScreen *screen, const wchar_t *seed, const wchar_t *look) {
	wchar_t text[PATH_ROOM], now[PATH_ROOM];
	store_get(SECTION, L"seed", text);
	if (wcscmp(text, seed) != 0) return false;
	store_get(SECTION, L"look", text);
	if (wcscmp(text, look) != 0) return false;
	store_get(SECTION, L"shown", text);
	mark_now(screen, now);
	return *now && wcscmp(text, now) == 0;
}

/* Draws a pattern as large as the main monitor, where Windows shows the picture. `there` is set, and
 * nothing drawn, if it's shown already. */
static bool draw(LockScreen *screen, Settings *settings, const wchar_t *path, bool again, bool *there) {
	int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
	if (w < 1 || h < 1 || w > RASTER_MOST || h > RASTER_MOST) return false;
	wchar_t text[PATH_ROOM], like[PATH_ROOM];
	Pattern pattern = choose(settings, again, w, h, text);
	Look look = look_now(settings);
	look_text(&look, like);
	*there = settings->lock_screen == LOCK_SAME && is_shown(screen, text, like);
	if (*there) return true;
	pattern = look_colors(pattern, &look);
	store_set(SECTION, L"seed", text);
	store_set(SECTION, L"look", like);
	uint8_t *pixels = malloc((size_t)w * h * 4);
	bool drawn = pixels && draw_pattern_sized(&pattern, settings->look.size, w, h, pixels) &&
		png_write(path, pixels, w, h);
	free(pixels);
	return drawn;
}

static bool set_next(bool again) {
	HANDLE turn = take_turn();
	if (!turn) return false;
	LockScreen *screen = open_lock_screen();
	Settings settings = store_load();
	wchar_t path[PATH_ROOM] = L"", mark[PATH_ROOM];
	bool there = false;
	bool done = screen && settings.lock_screen && (!again || looks_older(screen, &settings)) &&
		store_path(DRAWN, path) && backup(screen) && draw(screen, &settings, path, again, &there) &&
		(there || (store_set(SECTION, L"shown", OURS) && set_picture(screen, path)));
	if (done && !there) {
		mark_now(screen, mark);
		if (*mark) store_set(SECTION, L"shown", mark);
	}
	if (screen) {
		DeleteFileW(path); /* Windows has a copy of its own */
		screen->lpVtbl->Release(screen);
	}
	end_turn(turn);
	return done;
}

bool lock_next(void) { return set_next(false); }
bool lock_again(void) { return set_next(true); }

enum Restore lock_restore(void) {
	HANDLE turn = take_turn();
	if (!turn) return RESTORE_FAILED;
	if (!is_kept(L"kept")) {
		end_turn(turn);
		return RESTORED;
	}
	LockScreen *screen = open_lock_screen();
	wchar_t shown[PATH_ROOM], now[PATH_ROOM] = L"", path[PATH_ROOM];
	store_get(SECTION, L"shown", shown);
	if (screen) mark_now(screen, now);
	bool ours = wcscmp(shown, OURS) == 0;
	enum Restore restored = *now || ours ? RESTORED : RESTORE_FAILED;
	if (!screen) restored = RESTORE_FAILED;
	else if (ours || (*shown && wcscmp(shown, now) == 0)) {
		if (!store_path(BEFORE, path) || !set_picture(screen, path)) restored = RESTORE_FAILED;
		else if (is_kept(L"spotlight")) restored = RESTORED_NOT_SPOTLIGHT;
	}
	if (screen) screen->lpVtbl->Release(screen);
	if (restored != RESTORE_FAILED) {
		store_set(SECTION, NULL, NULL); /* all of it */
		if (store_path(BEFORE, path)) store_delete(path);
	}
	end_turn(turn);
	return restored;
}

void lock_keep_picture(void) {
	wchar_t path[PATH_ROOM], kept[PATH_ROOM];
	if (!store_path(BEFORE, path)) return;
	HANDLE file = CreateFileW(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (file == INVALID_HANDLE_VALUE) return;
	uint8_t first = 0;
	DWORD got;
	bool png = ReadFile(file, &first, 1, &got, NULL) && first == 0x89;
	CloseHandle(file);
	if (store_path(png ? L"Earlier lock screen.png" : L"Earlier lock screen.jpg", kept))
		MoveFileExW(path, kept, MOVEFILE_REPLACE_EXISTING);
	store_set(SECTION, NULL, NULL); /* or it would count as kept still */
}
