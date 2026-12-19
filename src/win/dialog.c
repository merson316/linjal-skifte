#include "dialog.h"

#include <commctrl.h>
#include <shellapi.h>

#include "com.h"
#include "install.h"
#include "store.h"
#include "tray.h"

static const wchar_t *const MINUTES_TEXT[MINUTES_COUNT] = {L"1 minute", L"5 minutes",
	L"15 minutes", L"30 minutes", L"1 hour", L"4 hours", L"12 hours", L"1 day"};
static const wchar_t *const SECONDS_TEXT[SECONDS_COUNT] = {L"10 seconds", L"30 seconds",
	L"1 minute", L"5 minutes"};

static bool is_ticked(HWND dialog, int id) { return IsDlgButtonChecked(dialog, id) == BST_CHECKED; }

static void fill_list(HWND dialog, int id, const wchar_t *const *texts, const int *values, int count,
	int chosen) {
	for (int i = 0; i < count; i++) {
		SendDlgItemMessageW(dialog, id, CB_ADDSTRING, 0, (LPARAM)texts[i]);
		if (values[i] == chosen) SendDlgItemMessageW(dialog, id, CB_SETCURSEL, (WPARAM)i, 0);
	}
}

static int chosen_in(HWND dialog, int id, const int *values) {
	return values[SendDlgItemMessageW(dialog, id, CB_GETCURSEL, 0, 0)];
}

static void fill_ticks(HWND dialog, int first, const char *const *names, int count, uint32_t bits) {
	for (int i = 0; i < count; i++) {
		SetDlgItemTextA(dialog, first + i, names[i]);
		CheckDlgButton(dialog, first + i, bits >> i & 1);
	}
}

static uint32_t ticks_in(HWND dialog, int first, int count) {
	uint32_t bits = 0;
	for (int i = 0; i < count; i++) bits |= (uint32_t)is_ticked(dialog, first + i) << i;
	return bits;
}

/* There has to be something to draw, and something to draw it in. */
static void allow_ok(HWND dialog) {
	bool colors = ticks_in(dialog, IDC_SETS, SET_COUNT) || is_ticked(dialog, IDC_MADE_UP);
	EnableWindow(GetDlgItem(dialog, IDOK), ticks_in(dialog, IDC_KINDS, KIND_COUNT) && colors);
}

static void fill(HWND dialog, HINSTANCE instance) {
	Settings s = store_load();
	SendMessageW(dialog, WM_SETICON, ICON_BIG, (LPARAM)LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP)));
	SendMessageW(dialog, WM_SETICON, ICON_SMALL,
		(LPARAM)LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
			GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
	fill_list(dialog, IDC_MINUTES, MINUTES_TEXT, MINUTES, MINUTES_COUNT, s.wallpaper_minutes);
	fill_list(dialog, IDC_SECONDS, SECONDS_TEXT, SECONDS, SECONDS_COUNT, s.saver_seconds);
	fill_ticks(dialog, IDC_KINDS, KIND_NAMES, KIND_COUNT, s.kinds);
	fill_ticks(dialog, IDC_SETS, SET_NAMES, SET_COUNT, s.sets);
	CheckDlgButton(dialog, IDC_MADE_UP, s.made_up);
	CheckDlgButton(dialog, IDC_STARTUP, install_startup_get());
	CheckDlgButton(dialog, IDC_SAVER, install_saver_get());
	if (install_is_screensaver_file()) {
		/* Opened from Windows' dialog, this is the screensaver's copy: it can't start the tray
		 * at sign-in, and can't delete itself. */
		EnableWindow(GetDlgItem(dialog, IDC_STARTUP), FALSE);
		EnableWindow(GetDlgItem(dialog, IDC_REMOVE), FALSE);
	}
	allow_ok(dialog);
}

static void say(HWND dialog, const wchar_t *text, UINT icon) {
	MessageBoxW(dialog, text, APP_NAME, MB_OK | icon);
}

/* Saves what's chosen. False, with the window left open, if something couldn't be done. */
static bool save(HWND dialog) {
	Settings s = store_load();
	s.wallpaper_minutes = chosen_in(dialog, IDC_MINUTES, MINUTES);
	s.saver_seconds = chosen_in(dialog, IDC_SECONDS, SECONDS);
	s.kinds = ticks_in(dialog, IDC_KINDS, KIND_COUNT);
	s.sets = ticks_in(dialog, IDC_SETS, SET_COUNT);
	s.made_up = is_ticked(dialog, IDC_MADE_UP);
	bool startup = is_ticked(dialog, IDC_STARTUP), saver = is_ticked(dialog, IDC_SAVER);
	if (startup != install_startup_get() && !install_startup_set(startup)) {
		say(dialog, L"Windows didn't let Skifte change what starts when you sign in.", MB_ICONWARNING);
		return false;
	}
	if (saver != install_saver_get() && !(com_start() && install_saver_set(saver))) {
		say(dialog, L"Windows didn't let Skifte change the screensaver.", MB_ICONWARNING);
		return false;
	}
	if (!store_save(&s)) {
		say(dialog, L"The settings couldn't be saved.", MB_ICONWARNING);
		return false;
	}
	HWND tray = FindWindowW(TRAY_CLASS, NULL);
	if (tray) PostMessageW(tray, TRAY_RELOAD, 0, 0);
	return true;
}

/* True if it's all gone. */
static bool take_away(HWND dialog) {
	if (MessageBoxW(dialog,
			L"Remove Skifte? This restores your earlier wallpaper and screensaver and deletes "
			L"Skifte's settings.",
			APP_NAME, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
		return false;
	enum Restore restored = com_start() ? install_remove() : RESTORE_FAILED;
	if (restored == RESTORE_FAILED) {
		say(dialog, L"Your earlier wallpaper couldn't be restored, so Skifte's settings were kept. "
			L"You can choose a wallpaper in the background settings and try again.", MB_ICONWARNING);
		return false;
	}
	if (restored == RESTORED_NOT_SPOTLIGHT) {
		say(dialog, L"Windows doesn't let apps turn Spotlight back on. You can do it in the "
			L"background settings.", MB_ICONINFORMATION);
		ShellExecuteW(NULL, L"open", L"ms-settings:personalization-background", NULL, NULL,
			SW_SHOWNORMAL);
	}
	return true;
}

static INT_PTR CALLBACK on_message(HWND dialog, UINT message, WPARAM w, LPARAM l) {
	if (message == WM_INITDIALOG) {
		fill(dialog, (HINSTANCE)l);
		return TRUE;
	}
	if (message != WM_COMMAND) return FALSE;
	int id = LOWORD(w);
	switch (id) {
	case IDOK:
		if (save(dialog)) EndDialog(dialog, IDOK);
		return TRUE;
	case IDCANCEL: EndDialog(dialog, IDCANCEL); return TRUE;
	case IDC_REMOVE:
		if (take_away(dialog)) EndDialog(dialog, IDCANCEL);
		return TRUE;
	case IDC_WAIT_TIME:
		ShellExecuteW(dialog, NULL, L"control.exe", L"desk.cpl,,@screensaver", NULL, SW_SHOWNORMAL);
		return TRUE;
	}
	if (HIWORD(w) == BN_CLICKED) allow_ok(dialog);
	return FALSE;
}

int dialog_run(HINSTANCE instance, HWND owner) {
	HWND open = FindWindowW(DIALOG_CLASS, NULL);
	if (open) {
		SetForegroundWindow(open);
		return EXIT_DONE;
	}
	/* The manifest asks for the version of the controls that looks like today's Windows; it
	 * takes effect once this is loaded. */
	HMODULE library = LoadLibraryW(L"comctl32.dll");
	BOOL(WINAPI *prepare)(const INITCOMMONCONTROLSEX *) =
		library ? (void *)GetProcAddress(library, "InitCommonControlsEx") : NULL;
	if (prepare) prepare(&(INITCOMMONCONTROLSEX){sizeof(INITCOMMONCONTROLSEX), ICC_STANDARD_CLASSES});
	/* A class of its own, so that it can be found while it's open. */
	WNDCLASSW kind = {.lpfnWndProc = DefDlgProcW, .cbWndExtra = DLGWINDOWEXTRA, .hInstance = instance,
		.hCursor = LoadCursorW(NULL, IDC_ARROW), .lpszClassName = DIALOG_CLASS};
	RegisterClassW(&kind);
	INT_PTR done = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_SETTINGS), owner, on_message,
		(LPARAM)instance);
	return done > 0 ? EXIT_DONE : EXIT_FAILED;
}
