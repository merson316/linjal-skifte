/* One program that runs in several ways, by how it's started:
 *
 *   (nothing)                        the tray, or settings if the file is a .scr
 *   --at-sign-in                     the tray, without a word about it
 *   --render next [seed]             draws and sets the wallpapers, then ends
 *   --render across seed             the same, as one picture across all monitors
 *   --render previous | forward | due | same
 *                                            draws and sets the wallpapers, then ends
 *   --render-file seed w h file      draws one PNG
 *   ... --on key                     only for one monitor: with --render next, forward or previous, --save, --link,
 *                                    --copy and --favourite
 *   --save [seed]                    saves what's on the desktop, or a seed's pattern, as large pictures
 *   ... seed process w h             of a seed, by what that process shares, for a screen of this size
 *   --link [seed]                    copies links to it
 *   --copy [seed]                    copies the picture itself
 *   --same-desktop                   gives the virtual desktop that's shown now the same as the others
 *   --favourite                      adds it to the favourites, or takes it away
 *   --open-link                      shows the pattern of a link on the clipboard
 *   --look-for-update                asks GitHub for the newest version, and says if it's newer
 *   --get-update                     opens the page to get it from
 *   --lock                           another picture for the lock screen, or the old one back
 *   --saver-file on | off            puts the screensaver's file in System32, or takes it away (as an administrator)
 *   --settings, /c, /c:window        settings
 *   --self-test part                 checks itself (tests/win/smoke.ps1)
 *   /s                               the screensaver
 *   /p window, /p:window             the screensaver inside Windows' own dialog
 */
#include <stdlib.h>

#include "app.h"

#include <shellapi.h>

#include "com.h"
#include "core/raster.h"
#include "desktop.h"
#include "dialog.h"
#include "install.h"
#include "lock.h"
#include "png.h"
#include "saver.h"
#include "self_test.h"
#include "store.h"
#include "tray.h"
#include "update.h"

static int render_file(wchar_t **words) {
	int w = _wtoi(words[1]), h = _wtoi(words[2]);
	if (w < 1 || h < 1 || w > RASTER_MOST || h > RASTER_MOST) return EXIT_FAILED;
	Pattern pattern = pattern_of(_wcstoui64(words[0], NULL, 10));
	uint8_t *pixels = malloc((size_t)w * h * 4);
	bool done = pixels && com_start() && draw_pattern(&pattern, w, h, pixels) &&
		png_write(words[3], pixels, w, h);
	free(pixels);
	return done ? EXIT_DONE : EXIT_FAILED;
}

static bool for_one; /* monitor */

static int render(enum Render what, const uint64_t *wanted) {
	/* It's done in the background, so anything else goes first. */
	SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
	if (!com_start()) return EXIT_FAILED;
	bool done = desktop_render(what, wanted);
	dialog_gallery_changed();
	int lock_screen = store_load().lock_screen;
	if (lock_screen && what == RENDER_SAME) lock_again();
	else if (lock_screen == LOCK_SAME || (lock_screen == LOCK_ITS_OWN && what != RENDER_PREVIOUS && !for_one)) lock_next();
	return done ? EXIT_DONE : EXIT_FAILED;
}

static void tell_tray(WPARAM what, LPARAM value) {
	HWND tray = FindWindowW(TRAY_CLASS, NULL);
	if (tray) PostMessageW(tray, TRAY_TOLD, what, value);
}

static int same_desktop(void) {
	if (!com_start()) return EXIT_FAILED;
	desktop_same_here();
	return EXIT_DONE;
}

/* After the choice about the lock screen was changed. */
static int change_lock_screen(void) {
	if (!com_start()) return EXIT_FAILED;
	if (store_load().lock_screen) {
		if (lock_next()) return EXIT_DONE;
		MessageBoxW(NULL, L"The lock screen picture couldn't be changed. Your organisation may "
			L"manage it.", APP_TITLE, MB_OK | MB_ICONWARNING);
		return EXIT_FAILED;
	}
	enum Restore restored = lock_restore();
	if (restored == RESTORE_FAILED) lock_keep_picture();
	tell_lock_screen(NULL, restored);
	return restored == RESTORE_FAILED ? EXIT_FAILED : EXIT_DONE;
}

static int save_pictures(const uint64_t *seed) {
	if (com_start() && desktop_save_pictures(seed)) return EXIT_DONE;
	MessageBoxW(NULL, seed ? L"The picture couldn't be saved. Check that your Pictures folder can be written to." :
		L"The picture couldn't be saved. Check that the wallpaper is from Skifte and "
		L"that your Pictures folder can be written to.", APP_TITLE, MB_OK | MB_ICONWARNING);
	return EXIT_FAILED;
}

static int copy_picture(const uint64_t *seed) {
	if (com_start() && desktop_copy_picture(seed)) {
		tell_tray(TOLD_PICTURE, 0);
		return EXIT_DONE;
	}
	MessageBoxW(NULL, seed ? L"The picture couldn't be copied. Try again." : L"The picture couldn't be copied. Check that the wallpaper is from Skifte, then "
		L"try again.", APP_TITLE, MB_OK | MB_ICONWARNING);
	return EXIT_FAILED;
}

static int copy_links(const uint64_t *seed) {
	int count = com_start() ? desktop_copy_links(seed) : 0;
	HWND tray = FindWindowW(TRAY_CLASS, NULL);
	if (count && tray) PostMessageW(tray, TRAY_COPIED, (WPARAM)count, 0);
	if (count) return EXIT_DONE;
	MessageBoxW(NULL, seed ? L"The link couldn't be copied. Try again." : L"The link couldn't be copied. Check that the wallpaper is from Skifte, then "
		L"try again.", APP_TITLE, MB_OK | MB_ICONWARNING);
	return EXIT_FAILED;
}

static int favourite(void) {
	int changed = com_start() ? desktop_favourite() : 0;
	if (changed) dialog_gallery_changed();
	tell_tray(changed == FAVOURITES_NO_ROOM ? TOLD_FULL : changed > 0 ? TOLD_ADDED : changed < 0 ? TOLD_REMOVED : TOLD_NO_FAVOURITE, changed);
	return changed && changed != FAVOURITES_NO_ROOM ? EXIT_DONE : EXIT_FAILED;
}

static int open_link(void) {
	uint64_t seed;
	enum Copied copied = desktop_link_copied(&seed);
	if (copied != COPIED_LINK) {
		tell_tray(copied == COPIED_GONE ? TOLD_LINK_GONE : copied == COPIED_OFFLINE ? TOLD_OFFLINE
			: copied == COPIED_NEWER ? TOLD_NEWER_LINK : copied == COPIED_OTHER ? TOLD_OTHER_LINK : TOLD_NO_LINK, 0);
		return copied == COPIED_GONE ? EXIT_LINK_GONE : copied == COPIED_OFFLINE ? EXIT_OFFLINE
			: copied == COPIED_NEWER ? EXIT_LINK_NEWER : copied == COPIED_OTHER ? EXIT_LINK_OTHER : EXIT_FAILED;
	}
	HWND tray = FindWindowW(TRAY_CLASS, NULL);
	if (tray) PostMessageW(tray, TRAY_NEXT, 1, (LPARAM)seed);
	else store_set_wanted(seed);
	Settings settings = store_load();
	uint64_t used;
	int left_out = store_pick(&settings, seed, &used).left_out;
	if (left_out) tell_tray(TOLD_LEFT_OUT, left_out);
	return EXIT_DONE;
}

static int look_for_update(void) {
	bool fresh;
	SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
	if (!update_look(APP_VERSION, &fresh)) return EXIT_OFFLINE;
	if (fresh) tell_tray(TOLD_UPDATE, 0);
	return EXIT_DONE;
}

static bool is(const wchar_t *word, const wchar_t *name) { return lstrcmpiW(word, name) == 0; }

/* A window given as "/p 123" or "/p:123"; NULL if it's none. */
static HWND window_of(int count, wchar_t **words) {
	const wchar_t *number = words[0][2] == L':' ? &words[0][3] : count > 1 ? words[1] : L"";
	HWND window = (HWND)(UINT_PTR)_wcstoui64(number, NULL, 10);
	return IsWindow(window) ? window : NULL;
}

/* Whether a word is a switch that Windows starts screensavers with, alone or with ":window". */
static bool is_switch(const wchar_t *word, wchar_t letter) {
	return (word[0] == L'/' || word[0] == L'-') && towlower(word[1]) == letter &&
		(word[2] == 0 || word[2] == L':');
}

static int run(HINSTANCE instance, int count, wchar_t **words) {
	if (count > 2 && is(words[count - 2], L"--on")) {
		desktop_only_on(words[count - 1]);
		for_one = true;
		count -= 2;
	}
	if (count == 0)
		return install_is_screensaver_file() ? dialog_run(instance, NULL) : tray_run(instance, true);
	if (is(words[0], AT_SIGN_IN) && count == 1) return tray_run(instance, false);
	if (is(words[0], L"--render-file") && count == 5) return render_file(&words[1]);
	if (is(words[0], L"--render") && count == 2) {
		if (is(words[1], L"next")) return render(RENDER_NEXT, NULL);
		if (is(words[1], L"previous")) return render(RENDER_PREVIOUS, NULL);
		if (is(words[1], L"due")) return render(RENDER_DUE, NULL);
		if (is(words[1], L"forward")) return render(RENDER_FORWARD, NULL);
		if (is(words[1], L"same")) return render(RENDER_SAME, NULL);
	}
	if (is(words[0], L"--render") && count == 3 && (is(words[1], L"next") || is(words[1], L"across"))) {
		if (is(words[1], L"across")) desktop_across();
		uint64_t seed = _wcstoui64(words[2], NULL, 10);
		return render(RENDER_NEXT, &seed);
	}
	if (is(words[0], L"--self-test") && count == 2) return self_test(words[1]);
	if (is(words[0], L"--settings") && count == 1) return dialog_run(instance, NULL);
	/* Of what's on the desktop, or of a seed, as from the settings window, which shares what's chosen there. */
	if ((is(words[0], L"--save") || is(words[0], L"--link") || is(words[0], L"--copy")) && (count <= 3 || count == 5)) {
		uint64_t number = count >= 2 ? _wcstoui64(words[1], NULL, 10) : 0, *seed = count >= 2 ? &number : NULL;
		if (count >= 3) store_use_shared(wcstoul(words[2], NULL, 10));
		if (count == 5) desktop_for_screen(_wtoi(words[3]), _wtoi(words[4]));
		return is(words[0], L"--save") ? save_pictures(seed) : is(words[0], L"--link") ? copy_links(seed) : copy_picture(seed);
	}
	if (is(words[0], L"--same-desktop") && count == 1) return same_desktop();
	if (is(words[0], L"--lock") && count == 1) return change_lock_screen();
	if (is(words[0], L"--favourite") && count == 1) return favourite();
	if (is(words[0], L"--open-link") && count == 1) return open_link();
	if (is(words[0], L"--look-for-update") && count == 1) return look_for_update();
	if (is(words[0], L"--get-update") && count == 1) return update_open_page() ? EXIT_DONE : EXIT_FAILED;
	if (is(words[0], L"--saver-file") && count == 2 && (is(words[1], L"on") || is(words[1], L"off")))
		return install_saver_file(is(words[1], L"on")) ? EXIT_DONE : EXIT_FAILED;
	if (is_switch(words[0], L'c')) return dialog_run(instance, window_of(count, words));
	if (is_switch(words[0], L's')) return saver_run(instance, NULL);
	if (is_switch(words[0], L'p')) {
		HWND window = window_of(count, words);
		return window ? saver_run(instance, window) : EXIT_FAILED;
	}
	return EXIT_USAGE;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE before, wchar_t *line, int show) {
	(void)before, (void)line, (void)show;
	/* Libraries come from Windows' own folder, and never from the one this lies in: that may be
	 * Downloads, and one run of this is as an administrator. */
	SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
	int count;
	wchar_t **words = CommandLineToArgvW(GetCommandLineW(), &count);
	if (!words) return EXIT_FAILED;
	return run(instance, count - 1, words + 1);
}
