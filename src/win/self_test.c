#include "self_test.h"

#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "com.h"
#include "desktop.h"
#include "store.h"

#define EXPECT(x) \
	do { \
		if (!(x)) return __LINE__; \
	} while (0)

/* Run with a damaged settings file in place. */
static int settings(void) {
	Settings usual = settings_default(), got = store_load();
	EXPECT(memcmp(&got, &usual, sizeof got) == 0);
	Settings mine = {1440, 10, 1u << K_WASH | 1, 1u << 11, true, true};
	EXPECT(store_save(&mine) && store_exists());
	got = store_load();
	EXPECT(got.wallpaper_minutes == 1440 && got.saver_seconds == 10 && got.kinds == mine.kinds);
	EXPECT(got.sets == mine.sets && got.made_up && got.paused);

	EXPECT(store_last_change() == 0);
	EXPECT(store_now() > 1700000000);
	store_set_last_change(5000000000);
	EXPECT(store_last_change() == 5000000000);

	uint32_t seed;
	const wchar_t *monitor = L"\\\\?\\DISPLAY#DELA0\x00e5\x4e2d=;#5&1&0&UID4353#{e6f0}";
	EXPECT(!store_seed(monitor, &seed));
	store_set_seed(monitor, 4294967295u);
	EXPECT(store_seed(monitor, &seed) && seed == 4294967295u);
	EXPECT(store_new_seed() != store_new_seed());

	wchar_t text[PATH_ROOM];
	EXPECT(store_set(L"before", L"picture", L"C:\\B\x00f6" L"cker\\\x7535\x5f71.jpg"));
	store_get(L"before", L"picture", text);
	EXPECT(wcscmp(text, L"C:\\B\x00f6" L"cker\\\x7535\x5f71.jpg") == 0);
	store_get(L"before", L"nothing", text);
	EXPECT(text[0] == 0);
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
	EXPECT(desktop_backup());
	desktop_is_busy();
	return 0;
}

/* Every monitor's wallpaper is a picture of ours that's there. */
static int shown(void) {
	EXPECT(com_start());
	EXPECT(desktop_shows_ours());
	return 0;
}

static int restore(void) {
	EXPECT(com_start());
	EXPECT(desktop_restore() == RESTORED);
	return 0;
}

int self_test(const wchar_t *part) {
	if (lstrcmpiW(part, L"settings") == 0) return settings();
	if (lstrcmpiW(part, L"settings-usual") == 0) return usual();
	if (lstrcmpiW(part, L"desktop") == 0) return desktop();
	if (lstrcmpiW(part, L"shown") == 0) return shown();
	if (lstrcmpiW(part, L"restore") == 0) return restore();
	return EXIT_USAGE;
}
