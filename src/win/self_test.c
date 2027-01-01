#include "self_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "com.h"
#include "desktop.h"
#include "install.h"
#include "lock.h"
#include "store.h"
#include "update.h"
#include "png.h"
#include "core/link.h"
#include "core/swatch.h"

#define EXPECT(x) \
	do { \
		if (!(x)) return __LINE__; \
	} while (0)

/* Run with a damaged settings file in place. */
static int settings(void) {
	Settings usual = settings_default(), got = store_load();
	memcpy(usual.accent_colors, got.accent_colors, sizeof usual.accent_colors); /* Windows' own */
	usual.dark_now = got.dark_now;
	usual.lock_screen = LOCK_OFF; /* unless it's chosen */
	EXPECT(memcmp(&got, &usual, sizeof got) == 0);
	Settings mine = usual;
	mine.wallpaper_minutes = 1440;
	mine.saver_seconds = 10;
	mine.kinds = 1u << K_WASH | 1;
	mine.sets = 1u << 11;
	mine.made_up = mine.one_for_all = mine.paused = mine.accent = true;
	mine.own = 1 | 1u << 3;
	mine.own_colors[3][2] = 0xabcdef;
	mine.battery_waits = BATTERY_SAVER;
	mine.lock_screen = LOCK_ITS_OWN;
	mine.tone = TONE_DARK;
	mine.all_desktops = mine.saver_span = mine.its_own = true;
	mine.save_shape = SAVE_WIDE;
	mine.own_colors[0][3] = 0xfedcba;
	mine.look = (Look){150, 60, 20};
	mine.fade_ms = 3000;
	mine.span = mine.night_dims = true;
	mine.hotkey = mine.updates = false;
	mine.favourites = FAVOURITES_ONLY;
	EXPECT(store_save(&mine) && store_exists());
	got = store_load();
	EXPECT(memcmp(&got, &mine, sizeof got) == 0);

	EXPECT(store_last_change() == 0);
	EXPECT(store_now() > 1700000000);
	store_set_last_change(5000000000);
	EXPECT(store_last_change() == 5000000000);

	uint64_t seed;
	const wchar_t *monitor = L"\\\\?\\DISPLAY#DELA0\x00e5\x4e2d=;#5&1&0&UID4353#{e6f0}";
	EXPECT(!store_seed(monitor, &seed));
	store_set_seed(monitor, 4294967295u);
	EXPECT(store_seed(monitor, &seed) && seed == 4294967295u);
	EXPECT(!store_seed_before(monitor, &seed) && !store_any_before());
	for (uint32_t i = 1; i <= 12; i++) store_set_seed(monitor, i);
	store_set_seed(monitor, 12); /* the same again isn't another */
	EXPECT(store_any_before() && store_any_seed(&seed) && seed == 12);
	store_replace_seed(monitor, 13);
	EXPECT(store_seed(monitor, &seed) && seed == 13);
	EXPECT(store_seed_before(monitor, &seed) && seed == 11);
	Recent recent;
	store_recent(monitor, &recent);
	EXPECT(recent.count == 3 && recent.seeds[0] == 13 && recent.seeds[1] == 11 && recent.seeds[2] == 10);
	store_recent(L"another", &recent);
	EXPECT(recent.count == 0);
	for (uint32_t i = 11; i >= 3; i--) {
		EXPECT(store_seed_before(monitor, &seed) && seed == i);
		store_go_back(monitor);
		EXPECT(store_seed(monitor, &seed) && seed == i);
	}
	EXPECT(!store_seed_before(monitor, &seed) && !store_any_before());
	EXPECT(!store_take_wanted(&seed));
	store_set_seed(monitor, SEED_FIRST | 5);
	EXPECT(store_seed(monitor, &seed) && seed == (SEED_FIRST | 5));
	store_set_wanted(SEED_FIRST | 4294967295u);
	EXPECT(store_take_wanted(&seed) && seed == (SEED_FIRST | 4294967295u));
	store_set_seed(monitor, SEED_V1 | 6);
	EXPECT(store_seed(monitor, &seed) && seed == (SEED_V1 | 6));
	store_set_wanted(77);
	EXPECT(store_take_wanted(&seed) && seed == 77 && !store_take_wanted(&seed));
	EXPECT(store_new_seed() != store_new_seed());
	uint32_t accent[4] = {1, 2, 3, 4};
	store_accent(monitor, accent);
	EXPECT(accent[0] == 1 && accent[3] == 4);
	store_set_accent(monitor, (const uint32_t[]){0xffffff, 0x123456, 0, 7});
	store_accent(monitor, accent);
	EXPECT(accent[0] == 0xffffff && accent[1] == 0x123456 && accent[2] == 0 && accent[3] == 7);

	wchar_t text[PATH_ROOM];
	EXPECT(store_set(L"before", L"picture", L"C:\\B\x00f6" L"cker\\\x7535\x5f71.jpg"));
	store_get(L"before", L"picture", text);
	EXPECT(wcscmp(text, L"C:\\B\x00f6" L"cker\\\x7535\x5f71.jpg") == 0);
	store_get(L"before", L"nothing", text);
	EXPECT(text[0] == 0);

	/* Favourites, and links' patterns. */
	uint64_t favourites[FAVOURITES_MOST], used;
	EXPECT(store_favourites(favourites) == 0 && !store_is_favourite(5));
	char link[LINK_ROOM];
	Pattern nine = pattern_of(9);
	EXPECT(link_make(&nine, 100, 1920, 1080, link) && store_add_link(link, &seed) && seed_is_link(seed));
	Pattern got_link = store_pick(&mine, seed, &used);
	EXPECT(used == seed && got_link.kind == nine.kind && got_link.set == SET_LINK);
	EXPECT(!store_add_link("https://linjal.app/patterns#nothing", &used));
	uint64_t kept[2] = {seed_exact(7, SET_OWN), seed}; /* Cubes, which has its colours in the order they were chosen */
	EXPECT(store_change_favourites(kept, 2, true, &mine) == 2 && store_favourites(favourites) == 2);
	/* Its colours stay, whatever the user's own become. */
	Settings others = mine;
	others.own_colors[0][3] = 0x123456;
	got_link = store_pick(&others, kept[0], &used);
	EXPECT(got_link.colors[3].b == 0xba);
	EXPECT(favourites[0] == kept[0] && favourites[1] == kept[1] && store_is_favourite(seed));
	got_link = store_pick(&mine, kept[0], &used);
	EXPECT(got_link.colors[3].b == 0xba && used == kept[0]);
	store_set_seed(monitor, kept[0]);
	EXPECT(store_shown_are_favourites());
	uint64_t history[LATELY_MOST];
	EXPECT(store_lately(history) >= 2 && history[0] == kept[0] && history[1] == (SEED_V1 | 6));
	store_set_seed(monitor, 99);
	EXPECT(!store_shown_are_favourites());
	EXPECT(store_change_favourites(kept, 2, false, &mine) == 2 && store_favourites(favourites) == 0);
	/* As 1.4 kept them, and more than it could. */
	wchar_t list[PATH_ROOM];
	EXPECT(store_path(L"favourites.txt", list) && DeleteFileW(list) && store_set(L"state", L"favourites", L"281474976710657 7"));
	EXPECT(store_favourites(favourites) == 2);
	uint64_t many[FAVOURITES_MOST];
	for (int i = 0; i < FAVOURITES_MOST; i++) many[i] = seed_exact((uint64_t)i + 100, i % 17);
	EXPECT(store_change_favourites(many, FAVOURITES_MOST - 1, true, &mine) == FAVOURITES_NO_ROOM && store_favourites(favourites) == 2);
	EXPECT(store_change_favourites(many, FAVOURITES_MOST - 2, true, &mine) == FAVOURITES_MOST - 2);
	EXPECT(store_favourites(favourites) == FAVOURITES_MOST && favourites[0] == many[0]);
	store_get(L"state", L"favourites", text);
	EXPECT(!*text && store_change_favourites(many, 1, true, &mine) == 0);
	EXPECT(store_change_favourites(many, FAVOURITES_MOST - 2, false, &mine) == FAVOURITES_MOST - 2 && store_favourites(favourites) == 2);
	uint64_t old[2] = {favourites[0], favourites[1]};
	EXPECT(store_change_favourites(old, 2, false, &mine) == 2);

	/* The kinds that are new to the user. */
	uint64_t all = store_kinds_seen();
	EXPECT(all >> (KIND_COUNT - 1) == 1);
	store_set_kinds_seen(all & ~((uint64_t)1 << K_PENROSE));
	store_note_kinds();
	EXPECT(store_kinds_seen() == (all & ~((uint64_t)1 << K_PENROSE)));
	store_set(L"state", L"kinds-seen", NULL);
	EXPECT(store_kinds_seen() == all);
	store_note_kinds();
	store_get(L"state", L"kinds-seen", text);
	EXPECT(text[0] != 0);
	return 0;
}

/* Run with the files of the first version in place. */
static int old_files(void) {
	Settings s = store_load();
	EXPECT(s.kinds == ALL_KINDS);
	EXPECT(s.sets == (1 | 1u << 1)); /* there was one between them that's gone */
	uint64_t seed;
	EXPECT(store_any_seed(&seed) && seed == (SEED_FIRST | 5));
	EXPECT(store_take_wanted(&seed) && seed == (SEED_FIRST | 77));
	s.kinds = 1u << K_CELLS;
	EXPECT(store_save(&s));
	Settings again = store_load();
	EXPECT(memcmp(&again, &s, sizeof s) == 0);
	return 0;
}

static int usual(void) {
	Settings s = settings_default();
	EXPECT(store_save(&s));
	return 0;
}

/* Whether this Windows has a desktop that can be asked about its wallpaper. */
static int desktop(void) {
	EXPECT(com_start());
	EXPECT(desktop_backup(false));
	desktop_is_busy();
	return 0;
}

/* Every monitor's wallpaper is a picture of ours that's there. */
static int shown(void) {
	EXPECT(com_start());
	EXPECT(desktop_shows_ours());
	return 0;
}

static void read_registry(const wchar_t *key, const wchar_t *name, wchar_t value[PATH_ROOM]) {
	DWORD size = PATH_ROOM * sizeof(wchar_t);
	value[0] = 0;
	RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_SZ, NULL, value, &size);
}

static void write_registry(const wchar_t *key, const wchar_t *name, const wchar_t *value) {
	RegSetKeyValueW(HKEY_CURRENT_USER, key, name, REG_SZ, value,
		(DWORD)((wcslen(value) + 1) * sizeof(wchar_t)));
}

static const wchar_t RUN[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const wchar_t SAVERS[] = L"Control Panel\\Desktop";

static int startup(void) {
	wchar_t mine[PATH_ROOM], wanted[PATH_ROOM + 32], got[PATH_ROOM];
	GetModuleFileNameW(NULL, mine, PATH_ROOM);
	_snwprintf(wanted, ARRAYSIZE(wanted), L"\"%ls\" " AT_SIGN_IN, mine);
	EXPECT(install_startup_set(true) && install_startup_get());
	read_registry(RUN, APP_NAME, got);
	EXPECT(wcscmp(got, wanted) == 0);
	write_registry(RUN, APP_NAME, L"\"C:\\Old\\Skifte.exe\"");
	install_refresh();
	read_registry(RUN, APP_NAME, got);
	EXPECT(wcscmp(got, wanted) == 0);
	EXPECT(install_startup_set(false) && !install_startup_get());
	EXPECT(install_startup_set(false)); /* twice is fine */
	install_refresh();
	EXPECT(!install_startup_get());
	return 0;
}

/* For when this file is in the temporary folder. */
static int startup_temporary(void) {
	const wchar_t *old = L"\"C:\\Old\\Skifte.exe\"";
	wchar_t got[PATH_ROOM];
	install_startup_set(false);
	EXPECT(!install_startup_set(true) && !install_startup_get());
	write_registry(RUN, APP_NAME, old);
	install_refresh();
	read_registry(RUN, APP_NAME, got);
	install_startup_set(false);
	EXPECT(wcscmp(got, old) == 0);
	return 0;
}

static int saver(void) {
	const wchar_t *old = L"C:\\Windows\\System32\\Ribbons.scr";
	wchar_t mine[PATH_ROOM], got[PATH_ROOM];
	write_registry(SAVERS, L"SCRNSAVE.EXE", old);
	EXPECT(com_start() && install_saver_path(mine, PATH_ROOM));
	EXPECT(!install_saver_get());
	EXPECT(install_saver_set(true) && install_saver_get());
	read_registry(SAVERS, L"SCRNSAVE.EXE", got);
	EXPECT(wcscmp(got, mine) == 0 && GetFileAttributesW(mine) != INVALID_FILE_ATTRIBUTES);
	EXPECT(install_saver_set(false) && !install_saver_get());
	read_registry(SAVERS, L"SCRNSAVE.EXE", got);
	EXPECT(wcscmp(got, old) == 0 && GetFileAttributesW(mine) == INVALID_FILE_ATTRIBUTES);
	/* An older version is replaced. */
	EXPECT(install_saver_set(true) && !install_saver_is_old());
	HANDLE file = CreateFileW(mine, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING, 0, NULL);
	EXPECT(file != INVALID_HANDLE_VALUE && CloseHandle(file) && install_saver_is_old());
	EXPECT(install_saver_set(true) && !install_saver_is_old());
	EXPECT(install_saver_set(false));
	/* One in the data folder, from the first version, is given up for the one before; Windows'
	 * dialog may have written the short form of its path. */
	wchar_t first[PATH_ROOM], brief[PATH_ROOM];
	EXPECT(store_path(L"Skifte.scr", first));
	file = CreateFileW(first, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
	EXPECT(file != INVALID_HANDLE_VALUE && CloseHandle(file));
	EXPECT(GetShortPathNameW(first, brief, PATH_ROOM) && lstrcmpiW(brief, first) != 0);
	write_registry(SAVERS, L"SCRNSAVE.EXE", brief);
	install_refresh();
	read_registry(SAVERS, L"SCRNSAVE.EXE", got);
	EXPECT(wcscmp(got, old) == 0 && GetFileAttributesW(first) == INVALID_FILE_ATTRIBUTES);
	/* One chosen since then isn't Skifte's to change. */
	EXPECT(install_saver_set(true));
	write_registry(SAVERS, L"SCRNSAVE.EXE", L"C:\\Windows\\System32\\Mystify.scr");
	EXPECT(install_saver_set(false));
	read_registry(SAVERS, L"SCRNSAVE.EXE", got);
	EXPECT(wcscmp(got, L"C:\\Windows\\System32\\Mystify.scr") == 0);
	return 0;
}

/* Has a file open for a moment, as a virus scanner does. */
static DWORD WINAPI hold(void *file) {
	Sleep(200);
	CloseHandle(file);
	return 0;
}

static HANDLE hold_file(const wchar_t *path) {
	HANDLE file = CreateFileW(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	return file == INVALID_HANDLE_VALUE ? NULL : CreateThread(NULL, 0, hold, file, 0, NULL);
}

static int busy(void) {
	wchar_t path[PATH_ROOM], got[PATH_ROOM];
	EXPECT(store_set(L"state", L"busy", L"1") && store_path(L"state.ini", path));
	EXPECT(hold_file(path));
	EXPECT(store_set(L"state", L"busy", L"2"));
	store_get(L"state", L"busy", got);
	EXPECT(wcscmp(got, L"2") == 0);
	EXPECT(hold_file(path));
	EXPECT(store_delete(path) && GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES);
	EXPECT(!store_delete(path)); /* there's none */
	return 0;
}

static int remove_all(void) {
	EXPECT(com_start());
	EXPECT(install_startup_set(true) && install_saver_set(true));
	enum Restore lock_screen;
	EXPECT(install_remove(&lock_screen) == RESTORED && lock_screen == RESTORED);
	wchar_t chosen[PATH_ROOM], copy[PATH_ROOM];
	EXPECT(install_saver_path(copy, PATH_ROOM) && GetFileAttributesW(copy) == INVALID_FILE_ATTRIBUTES);
	read_registry(SAVERS, L"SCRNSAVE.EXE", chosen);
	EXPECT(!install_startup_get() && !wcsstr(chosen, L"Skifte"));
	return 0;
}

/* Makes it look as if another monitor was plugged in before the first change. */
static int other_monitor(void) {
	EXPECT(store_set(L"before", L"monitor0", L"another"));
	return 0;
}

static int restore(void) {
	EXPECT(com_start());
	EXPECT(desktop_restore() == RESTORED);
	return 0;
}

/* The colours of a picture that's written here: half black, half orange. */
static int picture(void) {
	enum { W = 200, H = 60, SIDE = 32 };
	static uint8_t pixels[W * H * 4], small[SIDE * SIDE * 4];
	wchar_t path[PATH_ROOM];
	uint32_t colors[4];
	EXPECT(com_start() && store_path(L"colours.png", path));
	for (int i = W * H / 2; i < W * H; i++) pixels[i * 4 + 1] = 0x80, pixels[i * 4 + 2] = 0xff;
	EXPECT(png_write(path, pixels, W, H) && picture_read(path, small, SIDE, SIDE));
	EXPECT(small[0] == 0 && small[2] == 0 && small[sizeof small - 4] == 0 && small[sizeof small - 3] == 0x80 && small[sizeof small - 2] == 0xff);
	swatch_of(small, SIDE * SIDE, colors);
	EXPECT(colors[0] == 0x000000 || colors[0] == 0xff8000);
	DeleteFileW(path);
	EXPECT(!picture_read(path, small, SIDE, SIDE));
	return 0;
}

/* The lock screen is to be what the main monitor shows. */
static int lock_same(void) {
	Settings s = settings_default();
	uint64_t seed;
	uint32_t accent[4];
	wchar_t kept[PATH_ROOM], first[PATH_ROOM], second[PATH_ROOM], text[24];
	EXPECT(s.lock_screen == LOCK_SAME && com_start() && store_save(&s));
	EXPECT(desktop_main_seed(&seed, accent) && lock_next());
	_snwprintf(text, ARRAYSIZE(text), L"%I64u", (unsigned long long)seed_kept(seed));
	store_get(L"lock-screen", L"seed", kept);
	EXPECT(wcscmp(kept, text) == 0);
	store_get(L"lock-screen", L"shown", first);
	EXPECT(lock_next()); /* there's nothing to change */
	store_get(L"lock-screen", L"shown", second);
	EXPECT(*first && wcscmp(first, second) == 0);
	EXPECT(lock_restore() != RESTORE_FAILED);
	return 0;
}

static int64_t size_of(const wchar_t *path) {
	WIN32_FILE_ATTRIBUTE_DATA about;
	if (!GetFileAttributesExW(path, GetFileExInfoStandard, &about)) return -1;
	return (int64_t)about.nFileSizeHigh << 32 | about.nFileSizeLow;
}

static int lock_screen(void) {
	Settings s = settings_default();
	wchar_t first[PATH_ROOM], second[PATH_ROOM], path[PATH_ROOM];
	EXPECT(com_start());
	EXPECT(!lock_next()); /* not while it isn't chosen */
	s.lock_screen = LOCK_ITS_OWN;
	EXPECT(store_save(&s));
	EXPECT(lock_next());
	store_get(L"lock-screen", L"shown", first);
	EXPECT(*first && store_path(L"lock-before.img", path) && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES);
	EXPECT(lock_next());
	store_get(L"lock-screen", L"shown", second);
	EXPECT(*second && wcscmp(first, second) != 0);
	EXPECT(lock_restore() != RESTORE_FAILED);
	EXPECT(GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES);
	store_get(L"lock-screen", L"shown", second);
	EXPECT(!*second && lock_restore() == RESTORED);
	/* Ended while one was being set, so nobody knows its mark: the old one still comes back. */
	EXPECT(lock_next());
	int64_t size = size_of(path);
	EXPECT(size > 0 && store_set(L"lock-screen", L"shown", L"?") && lock_restore() != RESTORE_FAILED);
	EXPECT(lock_next());
	/* Windows compresses it again each time. */
	int64_t again = size_of(path);
	EXPECT(again > size * 49 / 50 && again < size * 51 / 50);
	lock_keep_picture();
	EXPECT(size_of(path) == -1);
	EXPECT(store_path(L"Earlier lock screen.jpg", path));
	if (size_of(path) < 0) EXPECT(store_path(L"Earlier lock screen.png", path));
	EXPECT(size_of(path) == again);
	return 0;
}

/* Asks GitHub. */
static int update(void) {
	bool fresh;
	char version[VERSION_ROOM];
	int64_t now = store_now();
	EXPECT(!update_known(version));
	EXPECT(!update_due(now) && !update_due(now + 6 * 86400)); /* not at first */
	EXPECT(update_due(now + 8 * 86400) && !update_due(now + 8 * 86400));
	EXPECT(update_look("1.0", &fresh) && fresh);
	EXPECT(update_look("1.0", &fresh) && !fresh); /* said once */
	EXPECT(!update_due(now + 6 * 86400));
	EXPECT(!update_known(version) || version_is_newer(version, APP_VERSION));
	EXPECT(store_set(L"state", L"update", L"99.0") && update_known(version) && strcmp(version, "99.0") == 0);
	Settings settings = store_load();
	settings.updates = false;
	EXPECT(store_save(&settings) && !update_known(version));
	EXPECT(store_set(L"state", L"update", L"soon"));
	settings.updates = true;
	EXPECT(store_save(&settings) && !update_known(version));
	return 0;
}

int self_test(const wchar_t *part) {
	if (lstrcmpiW(part, L"lock-screen") == 0) return lock_screen();
	if (lstrcmpiW(part, L"lock-same") == 0) return lock_same();
	if (lstrcmpiW(part, L"picture") == 0) return picture();
	if (lstrcmpiW(part, L"update") == 0) return update();
	if (lstrcmpiW(part, L"settings") == 0) return settings();
	if (lstrcmpiW(part, L"old-files") == 0) return old_files();
	if (lstrcmpiW(part, L"settings-usual") == 0) return usual();
	if (lstrcmpiW(part, L"desktop") == 0) return desktop();
	if (lstrcmpiW(part, L"shown") == 0) return shown();
	if (lstrcmpiW(part, L"other-monitor") == 0) return other_monitor();
	if (lstrcmpiW(part, L"restore") == 0) return restore();
	if (lstrcmpiW(part, L"startup") == 0) return startup();
	if (lstrcmpiW(part, L"startup-temporary") == 0) return startup_temporary();
	if (lstrcmpiW(part, L"saver") == 0) return saver();
	if (lstrcmpiW(part, L"busy") == 0) return busy();
	if (lstrcmpiW(part, L"remove") == 0) return remove_all();
	return EXIT_USAGE;
}
