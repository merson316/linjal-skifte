/* The settings. Windows' own buttons, boxes and sliders, so that the keyboard and screen readers
 * work as everywhere, but painted here: Windows has no dark ones to give, nor any with pictures. */
#include "dialog.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "com.h"
#include "desktop.h"
#include "core/worth.h"
#include "core/raster.h"
#include "core/swatch.h"
#include "install.h"
#include "png.h"
#include "store.h"
#include "tray.h"
#include "ui.h"
#include "update.h"

#define GALLERY_STALE (WM_APP + 2) /* from another process of Skifte's */
#define PICTURE (WM_APP + 1) /* one is drawn: what it is (Drawn), and the pixels to keep or free */
#define LINK_OPENED (WM_APP + 3) /* what came of it, one of enum Copied */
#define PREVIEW KIND_COUNT   /* its number; the kinds' own come first */
#define DESKTOP (PREVIEW + 1) /* what's on it */
#define BIG_COUNT 2
#define RECENT_SHOWN LATELY_MOST
#define GALLERY (PREVIEW + BIG_COUNT) /* the first of the gallery's: the recent ones, then the favourites */
#define GALLERY_COUNT (RECENT_SHOWN + FAVOURITES_MOST)
#define PICTURE_COUNT (GALLERY + GALLERY_COUNT)

/* Sizes are in pixels at 96 to the inch. */
enum {
	WIDTH = 860, HEIGHT = 584, RAIL = 340,
	LEFT = RAIL + 24, ACROSS = WIDTH - LEFT - 24, /* of a page */
	DESK_W = 308, DESK_H = 173, /* what's on the desktop */
	PREVIEW_Y = 60, PREVIEW_W = ACROSS, PREVIEW_H = 266, UNDER_Y = PREVIEW_Y + PREVIEW_H + 4,
	DROP_W = (ACROSS - 8) / 2, DROP_H = 52, DROP_Y = UNDER_Y + 32, THIRD = (ACROSS - 2 * 10) / 3,
	PHONE_ACROSS = 1080, PHONE_DOWN = 2340,
	VIEW_TOP = 80, VIEW_BOTTOM = 522, /* of the part of the page that scrolls */
	TILE_W = 110, TILE_STEP = 120, TILES = 4, /* across */
	TILE_IN = 3, /* to the picture, for the ring of the one that has the focus */
	KIND_PICTURE_H = 72, KIND_H = KIND_PICTURE_H + 2 * TILE_IN + 18, SET_H = 66,
	TICK = 30, /* the button in a tile's corner */
	PICK_W = 72, PICK_H = 52, PICKS = 6, /* the gallery's */
	CARD_H = 60,
	/* The gallery: what was shown, two cards, and the favourites for as far as they go. */
	RECENT_Y = VIEW_TOP + 34, GALLERY_CARDS_Y = RECENT_Y + PICK_H + 14, FAVOURITES_Y = GALLERY_CARDS_Y + 2 * (CARD_H + 8) + 40,
};

enum Page { P_PATTERNS, P_COLORS, P_CREATE, P_SCHEDULE, P_SAVER, P_GALLERY, P_ADVANCED, PAGE_COUNT, P_ALWAYS = PAGE_COUNT };

static const struct {
	const wchar_t *name;
	wchar_t icon;
} PAGES[PAGE_COUNT] = {{L"Patterns", 0xe80a}, {L"Colours", 0xe790}, {L"Create", 0xe771}, {L"Schedule", 0xe823},
	{L"Screensaver", 0xe7f4}, {L"Gallery", 0xe91b}, {L"Advanced", 0xe9e9}};

static const wchar_t *const SECONDS_TEXT[SECONDS_COUNT] = {L"10 seconds", L"30 seconds",
	L"1 minute", L"5 minutes"};
static const wchar_t *const FADES_TEXT[FADES_COUNT] = {L"None", L"1 second", L"3 seconds"};
static const int SHAPES[SAVE_SHAPES_COUNT] = {SAVE_AS_MONITOR, SAVE_WIDE, SAVE_PHONE};
static const wchar_t *const SHAPES_TEXT[SAVE_SHAPES_COUNT] = {L"Match monitor (8K)", L"16:9 (7680 x 4320)",
	L"Phone (2160 x 4680)"};
static const int BATTERY[BATTERY_CHOICES] = {BATTERY_NEVER, BATTERY_SAVER, BATTERY_ALWAYS};
static const wchar_t *const BATTERY_TEXT[BATTERY_CHOICES] = {L"Never", L"Energy saver", L"On battery"};
static const int LOCKS[LOCK_CHOICES] = {LOCK_OFF, LOCK_SAME, LOCK_ITS_OWN};
static const wchar_t *const LOCKS_TEXT[LOCK_CHOICES] = {L"Off", L"Same as wallpaper", L"Different pattern"};
static const int TONES[TONE_CHOICES] = {TONE_OFF, TONE_LIGHT, TONE_DARK, TONE_MATCH};
static const wchar_t *const TONES_TEXT[TONE_CHOICES] = {L"Off", L"Light", L"Dark", L"Match Windows"};
enum { EACH_OWN, ALL_ALIKE, ACROSS_ALL, MONITORS_CHOICES };
static const int MONITORS_VALUES[MONITORS_CHOICES] = {EACH_OWN, ALL_ALIKE, ACROSS_ALL};
static const wchar_t *const MONITORS_TEXT[MONITORS_CHOICES] = {L"Different on each",
	L"Same on all", L"Span all"};
static const int FAVOURITES_VALUES[FAVOURITES_CHOICES] = {FAVOURITES_NEVER, FAVOURITES_SOMETIMES,
	FAVOURITES_OFTEN, FAVOURITES_ONLY};
static const wchar_t *const FAVOURITES_TEXT[FAVOURITES_CHOICES] = {L"Never", L"Sometimes", L"Often",
	L"Only favourites"};

enum Type {
	T_PAGE,    /* a line of the list of pages */
	T_BUTTON,
	T_MAIN,    /* a button in the accent colour */
	T_LINK,    /* only words */
	T_KIND,    /* a pattern's picture */
	T_SET,     /* colours */
	T_TICK,    /* the round mark in a tile's corner, to choose it */
	T_OWN,     /* one of the user's colours */
	T_SWITCH,  /* a whole line with something to turn on */
	T_CHOICE,  /* a whole line with a list to choose from */
	T_ACTION,  /* a whole line that does something */
	T_SLIDER,
	T_PICK,    /* a picture in the gallery */
	T_HEART,   /* to make what's shown a favourite */
	T_TIME,    /* a time of day to choose */
	T_CHECK,   /* a small box to tick, with words beside it */
	T_BACK,    /* to have the one before again */
	T_DROP,    /* a list with pictures to choose from */
	T_DESK,    /* the picture of what's on the desktop */
};

typedef struct {
	int id;
	enum Type type;
	int page, x, y, w, h;
	const wchar_t *text, *more;
	HWND window;
	bool scrolls; /* on a page that scrolls, in the window that does */
} Control;

#define MOST_CONTROLS 600
_Static_assert(KIND_COUNT <= 64 && SET_COUNT < 32, "the chosen ones are bits of a number that settings.ini can hold");
_Static_assert(IDC_SETS + SET_NUMBERS <= IDC_OWN && IDC_TRY_SETS + SET_NUMBERS <= IDC_GROUP_ALL && KIND_COUNT + SET_NUMBERS <= 100 && IDC_SETS - IDC_KINDS >= KIND_COUNT && IDC_TRY_SETS - IDC_TRY_KINDS >= KIND_COUNT,
	"each has a number of its own");
_Static_assert(2 * (KIND_COUNT + SET_NUMBERS) + GALLERY_COUNT + 90 <= MOST_CONTROLS, "there's room for all controls");

/* The headings over the tiles: the styles of patterns, then Linjal's colours and the user's. */
enum { GROUP_SETS = STYLE_COUNT, GROUP_YOURS, GROUP_COUNT };
static const wchar_t *const GROUP_NAMES[GROUP_COUNT] = {L"Scenes", L"Graphic", L"Fabric and tiles", L"Abstract",
	L"Linjal's sets", L"Yours"};

static const int HOTKEYS[HOTKEY_CHOICES] = {HOTKEY_NONE, HOTKEY_S, HOTKEY_P, HOTKEY_N};
static const wchar_t *const HOTKEYS_TEXT[HOTKEY_CHOICES] = {L"No keys", L"Win+Alt+S", L"Win+Alt+P", L"Win+Alt+N"};

static struct {
	HWND window;
	HINSTANCE instance;
	int dpi;
	Palette colors;
	HBRUSH page_brush, card_brush;
	HFONT body, strong, title, small, icons, small_icons;
	Control controls[MOST_CONTROLS];
	int count, page;
	HWND scroller;            /* holds the controls of the pages that scroll */
	int scroll[PAGE_COUNT];   /* how far each is scrolled, in pixels */
	int tall[PAGE_COUNT];     /* and how tall it is, at 96 to the inch */
	int group_y[GROUP_COUNT], group_count[GROUP_COUNT], own_y;
	int drag_y, drag_scroll;  /* where the scroll bar was taken */
	uint64_t kinds_seen;      /* those without a "New" mark */

	Settings settings;
	bool first_run, startup, saver;
	bool started;   /* by saving at the first run: the tray is on its way */
	bool saver_old; /* the screensaver's file is of an earlier version, and saving replaces it */
	/* As they were before the user changed them here; they can be changed elsewhere too. */
	bool startup_before, saver_before, asked_to_update;
	int minutes_before, lock_before;
	int own;         /* which of the user's own colours are shown to be changed, by their place */
	int text_scale;  /* how large Windows is to have text, in percent */
	bool com;
	Desk desk;             /* the monitors */
	int desk_at;           /* the one shown at the top left */
	bool desk_known;       /* whether it shows something of Skifte's */
	uint64_t first;        /* what it's to show at the first start */
	uint64_t desk_seed;
	Pattern desk_shown;
	/* The page to create with: what's asked for, -1 for any, and for which monitor, or one of TARGETS. */
	int make_kind, make_set, target;
	bool made;     /* whether there's anything there yet */
	uint64_t seed; /* of its preview */
	uint64_t past[32]; /* those it showed before, the last at the end */
	int past_count;
	Settings loaded; /* what was there when the window opened, or was last saved */
	int gallery_shift; /* how much lower things are for a second row of what was shown */
	Recent recent; /* those before it */
	Pattern shown;
	int monitors; /* one of MONITORS_VALUES */
	bool gallery_changed; /* some of its pictures are to be drawn */
	bool gallery_stale[GALLERY_COUNT]; /* those */
	Look gallery_look; /* that they were drawn with */
	int gallery_turn;  /* counts the times it changed: a picture of an earlier one may be another's */
	HWND left;         /* what had the focus when another window was turned to */
	bool opening_link;
	uint64_t gallery[GALLERY_COUNT]; /* 0 where there's none */
	uint32_t *pictures[PICTURE_COUNT];
	SIZE sizes[PICTURE_COUNT];
} dialog;

enum TARGETS { TARGET_ALL = SCREENS_MOST, TARGET_PHONE };

static int px(int at_96) { return MulDiv(at_96, dialog.dpi, 96); }

/* --- Pictures, drawn by a thread of their own --- */

static struct {
	CRITICAL_SECTION lock;
	HANDLE thread, wake;
	bool quit;
	struct {
		bool wanted;
		Pattern pattern;
		SIZE screen, size;
	} big[BIG_COUNT]; /* from PREVIEW on */
	int kinds_drawn;
	/* Those of the gallery's that are in view and not drawn yet. */
	struct Wanted {
		int at;
		Pattern pattern;
	} *gallery; /* large, and only for this window */
	int gallery_count, gallery_drawn;
	int gallery_turn;
	int size;
	SIZE screen, tile, pick;
} artist;

#define IN_VIEW_MOST 80 /* pictures of the gallery */

/* A seed for each kind that makes a picture which shows well in a tile. */
static const uint32_t SEEDS[KIND_COUNT] = {52, 4, 7, 10, 3, 14, 11, 14, 7, 12, 10, 10, 2, 10, 10,
	14, 43, 14, 4, 7, 7, 7, 4, 10, 7, 16, 4, 12, 12, 7, 25, 27, 5, 2, 18, 5, 1, 1, 11, 20, 1, 38, 18, 3,
	18, 4, 20, 14, 12, 26, 7, 4, 14, 14, 19,
	9, 20, 25, 10, 10, 21, 15, 12, 29};

/* Takes the next picture to draw; the large ones go first. False if there's none. */
static bool next_picture(int *number, int *turn, Pattern *pattern, int *percent, SIZE *screen, SIZE *size) {
	*turn = artist.gallery_turn & 0xff;
	for (int i = 0; i < BIG_COUNT; i++) {
		if (!artist.big[i].wanted) continue;
		artist.big[i].wanted = false;
		*number = PREVIEW + i;
		*pattern = artist.big[i].pattern;
		*percent = artist.size;
		*screen = artist.big[i].screen;
		*size = artist.big[i].size;
		return true;
	}
	if (artist.gallery_drawn < artist.gallery_count) {
		const struct Wanted *wanted = &artist.gallery[artist.gallery_drawn++];
		*number = GALLERY + wanted->at;
		*pattern = wanted->pattern;
		*percent = artist.size;
		*screen = artist.screen;
		*size = artist.pick;
		return true;
	}
	if (artist.kinds_drawn == KIND_COUNT) return false;
	*number = KIND_ORDER[artist.kinds_drawn++];
	*pattern = pattern_random_of(SEEDS[*number], (enum Kind)*number);
	/* Or there'd be too much in it to see at this size. */
	*percent = *number == K_HEATMAP ? 250 : *number == K_DITHER ? 300 : *number == K_CITY ? 170 : *number == K_PIXEL_LAND ? 40 :
		*number == K_SASHIKO || *number == K_WEAVE || *number == K_ONE_LINE || *number == K_OP_ART ? 200 : 130;
	*screen = *size = artist.tile;
	return true;
}

static DWORD WINAPI draw_pictures(void *window) {
	for (;;) {
		int number = 0, turn = 0, percent = 100;
		Pattern pattern = {0};
		SIZE screen = {0}, size = {0};
		EnterCriticalSection(&artist.lock);
		bool quit = artist.quit, any = !quit && next_picture(&number, &turn, &pattern, &percent, &screen, &size);
		LeaveCriticalSection(&artist.lock);
		if (quit) return 0;
		if (!any) {
			WaitForSingleObject(artist.wake, INFINITE);
			continue;
		}
		uint32_t *pixels = malloc((size_t)size.cx * size.cy * 4);
		if (pixels && draw_preview_of(&pattern, percent, screen.cx, screen.cy, size.cx, size.cy, (uint8_t *)pixels) &&
			PostMessageW(window, PICTURE, (WPARAM)number | (WPARAM)turn << 16 | (WPARAM)size.cx << 24 | (WPARAM)size.cy << 40,
				(LPARAM)pixels))
			continue;
		free(pixels);
	}
}

static void start_artist(void) {
	artist.kinds_drawn = KIND_COUNT; /* nothing is wanted yet */
	artist.gallery = calloc(IN_VIEW_MOST, sizeof *artist.gallery);
	if (!artist.gallery) exit(EXIT_FAILED);
	InitializeCriticalSection(&artist.lock);
	artist.wake = CreateEventW(NULL, FALSE, FALSE, NULL);
	artist.thread = CreateThread(NULL, 0, draw_pictures, dialog.window, 0, NULL);
	SetThreadPriority(artist.thread, THREAD_PRIORITY_BELOW_NORMAL); /* the window goes first */
}

static void stop_artist(void) {
	EnterCriticalSection(&artist.lock);
	artist.quit = true;
	LeaveCriticalSection(&artist.lock);
	SetEvent(artist.wake);
	WaitForSingleObject(artist.thread, INFINITE);
	MSG left;
	while (PeekMessageW(&left, dialog.window, PICTURE, PICTURE, PM_REMOVE)) free((void *)left.lParam);
}

/* The main monitor. */
static SIZE screen_size(void) {
	SIZE screen = {GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
	if (screen.cx < 1 || screen.cy < 1) screen = (SIZE){1920, 1080};
	return screen;
}

/* How large a screen is when all of it has to fit in a place. */
static SIZE fitted(SIZE screen, SIZE most) {
	SIZE size = most;
	if ((int64_t)screen.cx * most.cy > (int64_t)screen.cy * most.cx) size.cy = MulDiv(most.cx, screen.cy, screen.cx);
	else size.cx = MulDiv(most.cy, screen.cx, screen.cy);
	if (size.cx < 1) size.cx = 1;
	if (size.cy < 1) size.cy = 1;
	return size;
}

static SIZE size_of(const RECT *r) {
	SIZE size = {r->right - r->left, r->bottom - r->top};
	return size.cx < 1 || size.cy < 1 ? screen_size() : size;
}

/* The screen that a wallpaper is created for. */
static SIZE target_size(void) {
	if (dialog.target == TARGET_PHONE) return (SIZE){PHONE_ACROSS, PHONE_DOWN};
	return size_of(dialog.target == TARGET_ALL ? &dialog.desk.all : &dialog.desk.list[dialog.target].at);
}

/* The one at the top left, or all if it has one picture across them. */
static SIZE desk_size(void) { return size_of(dialog.desk.spanned ? &dialog.desk.all : &dialog.desk.list[dialog.desk_at].at); }

static SIZE big_size(int number) {
	return number == PREVIEW ? fitted(target_size(), (SIZE){px(PREVIEW_W), px(PREVIEW_H)}) :
		fitted(desk_size(), (SIZE){px(DESK_W), px(DESK_H)});
}

/* Of the picture in a pattern's tile: what's left between the tile's edges, which are rounded to
 * pixels each on their own. */
static SIZE tile_picture_size(void) {
	return (SIZE){px(TILE_W) - 2 * px(TILE_IN), px(KIND_PICTURE_H)};
}

static bool is_in_view(int id);

/* Asks for the gallery's pictures that can be seen and aren't drawn; the artist's lock is held. */
static void want_gallery(void) {
	artist.gallery_count = artist.gallery_drawn = 0;
	for (int i = 0; i < GALLERY_COUNT && artist.gallery_count < IN_VIEW_MOST; i++) {
		if (!dialog.gallery[i] || !dialog.gallery_stale[i] || !is_in_view(IDC_RECENT + i)) continue;
		uint64_t used;
		struct Wanted *wanted = &artist.gallery[artist.gallery_count++];
		wanted->at = i;
		wanted->pattern = store_pick(&dialog.settings, dialog.gallery[i], &used);
		look_colors(&wanted->pattern, &dialog.settings.look);
	}
	artist.gallery_turn = dialog.gallery_turn;
	dialog.gallery_changed = false;
	dialog.gallery_look = dialog.settings.look;
}

/* When others have come into view. */
static void want_more_gallery(void) {
	if (!artist.thread) return;
	EnterCriticalSection(&artist.lock);
	want_gallery();
	LeaveCriticalSection(&artist.lock);
	SetEvent(artist.wake);
}

static void want_pictures(bool kinds) {
	if (!artist.thread) return; /* it starts once the window has its size */
	EnterCriticalSection(&artist.lock);
	/* As it would be on the desktop now. */
	SYSTEMTIME now;
	GetLocalTime(&now);
	Look look = look_at(&dialog.settings, now.wHour * 60 + now.wMinute);
	for (int i = 0; i < BIG_COUNT; i++) {
		const bool desk = PREVIEW + i == DESKTOP;
		artist.big[i].wanted = desk ? dialog.desk_known : dialog.made;
		artist.big[i].pattern = desk ? dialog.desk_shown : dialog.shown;
		artist.big[i].screen = desk ? desk_size() : target_size();
		artist.big[i].size = big_size(PREVIEW + i);
		look_colors(&artist.big[i].pattern, &look);
	}
	artist.size = dialog.settings.look.size;
	artist.screen = screen_size();
	artist.tile = tile_picture_size();
	artist.pick = (SIZE){px(PICK_W), px(PICK_H)};
	if (kinds) artist.kinds_drawn = 0;
	/* Those of the gallery that are kept are of another size now, or another look. */
	for (int i = 0; kinds && i < GALLERY_COUNT; i++) dialog.gallery_stale[i] = dialog.gallery[i] != 0;
	if (kinds) dialog.gallery_turn++;
	if (kinds || dialog.gallery_changed) want_gallery();
	LeaveCriticalSection(&artist.lock);
	SetEvent(artist.wake);
}

/* --- What's chosen --- */

static Control *control_of(int id) {
	for (int i = 0; i < dialog.count; i++)
		if (dialog.controls[i].id == id) return &dialog.controls[i];
	return NULL;
}

static void repaint(int id) {
	Control *c = control_of(id);
	if (c) InvalidateRect(c->window, NULL, FALSE);
}

static void tick(int id, bool on) {
	SendMessageW(control_of(id)->window, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
}

/* A tile and the tick in its corner, by the tile's id or the tick's. */
static bool is_kind(int id) {
	return (id >= IDC_KINDS && id < IDC_KINDS + KIND_COUNT) || (id >= IDC_TRY_KINDS && id < IDC_TRY_KINDS + KIND_COUNT);
}

static bool is_set(int id) {
	return (id >= IDC_SETS && id < IDC_SETS + SET_NUMBERS) || (id >= IDC_TRY_SETS && id < IDC_TRY_SETS + SET_NUMBERS);
}

static int number_of(int id) {
	return id - (id >= IDC_TRY_SETS ? IDC_TRY_SETS : id >= IDC_TRY_KINDS ? IDC_TRY_KINDS : id >= IDC_SETS ? IDC_SETS : IDC_KINDS);
}

static void repaint_tile(int id) {
	if (is_kind(id)) {
		repaint(IDC_TRY_KINDS + number_of(id));
		repaint(IDC_KINDS + number_of(id));
	} else if (is_set(id)) {
		repaint(IDC_TRY_SETS + number_of(id));
		repaint(IDC_SETS + number_of(id));
	}
}

/* Whether a tile's pattern or colours are chosen. */
static bool tile_on(int id) {
	const Settings *s = &dialog.settings;
	int n = number_of(id);
	if (is_kind(id)) return s->kinds >> n & 1;
	return settings_uses(s, n);
}

static void enable(int id, bool on) {
	HWND window = control_of(id)->window;
	if (!on && GetFocus() == window) SendMessageW(dialog.window, WM_NEXTDLGCTL, 0, FALSE);
	EnableWindow(window, on);
}

static void invalidate(int x, int y, int w, int h) {
	InvalidateRect(dialog.window, &(RECT){px(x), px(y), px(x + w), px(y + h)}, FALSE);
}

static void name_choice(int id);
static void name_hearts(void);
static void name_drops(void);
static bool in_use(bool kind);
static void name_time(int id);
static const wchar_t *why_not(void);
static void tick_startup(bool on);

/* Whether there's anything to save. */
static bool is_changed(void) {
	memcpy(dialog.loaded.accent_colors, dialog.settings.accent_colors, sizeof dialog.loaded.accent_colors);
	return memcmp(&dialog.loaded, &dialog.settings, sizeof dialog.loaded) || dialog.startup != dialog.startup_before ||
		dialog.saver != dialog.saver_before;
}

static void allow_save(void) {
	enable(IDOK, settings_possible(&dialog.settings) && (dialog.first_run || dialog.saver_old || is_changed()));
}

/* Only until the first save. Why nothing can be saved is said in the same place. */
static void show_startup_first(void) {
	const Control *c = control_of(IDC_STARTUP_FIRST);
	if (c) ShowWindow(c->window, why_not() || !dialog.first_run ? SW_HIDE : SW_SHOWNA);
}

/* Whether what's at the top left can be changed: by the tray, or before there is one. */
static bool tray_runs(void) { return dialog.first_run || dialog.started || FindWindowW(TRAY_CLASS, NULL); }

/* Whether the monitors can show something else each. */
static bool desks_differ(void) { return dialog.desk.count > 1 && !dialog.loaded.one_for_all && !dialog.desk.spanned; }

/* Takes what the monitor at the top left shows. At the first start that's what it will. */
static void take_desk(void) {
	const Placed *one = &dialog.desk.list[dialog.desk_at];
	const bool first = !one->ours && (dialog.first_run || dialog.started);
	Settings own = dialog.settings;
	uint64_t used;
	dialog.desk_known = one->ours || first;
	dialog.desk_seed = one->ours ? one->seed : dialog.first;
	if (one->ours) memcpy(own.accent_colors, one->accent, sizeof own.accent_colors);
	if (dialog.desk_known) dialog.desk_shown = store_pick(&own, dialog.desk_seed, &used);
	enable(IDC_DESK, desks_differ());
	enable(IDC_DESK_HEART, dialog.desk_known);
	enable(IDC_DESK_BACK, one->ours && one->screen.any_before && tray_runs());
	enable(IDC_DESK_NEXT, tray_runs() && (settings_possible(&dialog.settings) || !dialog.first_run));
}

/* After any choice: shows what comes of it. */
static void show_choice(void) {
	const Settings *s = &dialog.settings;
	static Look look; /* that they were last drawn with */
	Pattern was = dialog.shown, desk = dialog.desk_shown;
	allow_save();
	take_desk();
	enable(IDC_USE, dialog.target != TARGET_PHONE && tray_runs());
	/* The seed is kept exact, so that turning things on or off never changes the preview. */
	if (dialog.made) {
		uint64_t used;
		dialog.shown = store_pick(s, dialog.seed, &used);
	}
	repaint_tile(IDC_TRY_SETS + SET_MADE_UP); /* its colours come from the seed */
	for (int i = 0; i < GALLERY_COUNT; i++) repaint(IDC_RECENT + i);
	if (memcmp(&was, &dialog.shown, sizeof was) || memcmp(&desk, &dialog.desk_shown, sizeof desk) ||
		memcmp(&look, &s->look, sizeof look) || dialog.gallery_changed)
		want_pictures(false);
	look = s->look;
	name_hearts();
	name_drops();
	invalidate(0, 0, RAIL, 260);
	invalidate(LEFT, HEIGHT - 50, ACROSS - 240, 32);
	if (dialog.page == P_CREATE) invalidate(LEFT, PREVIEW_Y, ACROSS, UNDER_Y + 30 - PREVIEW_Y);
	show_startup_first();
}

static void fill_gallery(void);
static void draw_gallery_again(void);
static void describe(void);
static int favourites_shown(void);

/* Puts what's chosen into the controls. */
static void fill(void) {
	const Settings *s = &dialog.settings;
	for (int i = 0; i < KIND_COUNT; i++) tick(IDC_KINDS + i, s->kinds >> i & 1);
	for (int i = 0; i < SET_NUMBERS; i++)
		if (set_is_offered(i)) tick(IDC_SETS + i, settings_uses(s, i));
	name_choice(IDC_TONE);
	tick(IDC_DESKTOPS, s->all_desktops);
	tick(IDC_SAVER_SPAN, s->saver_span);
	tick(IDC_ITS_OWN, s->its_own);
	name_choice(IDC_LOCK);
	dialog.monitors = s->span ? ACROSS_ALL : s->one_for_all ? ALL_ALIKE : EACH_OWN;
	tick(IDC_NIGHT, s->night_dims);
	name_choice(IDC_HOTKEY);
	name_time(IDC_NIGHT_FROM);
	name_time(IDC_NIGHT_TO);
	enable(IDC_NIGHT_FROM, s->night_dims);
	enable(IDC_NIGHT_TO, s->night_dims);
	tick(IDC_UPDATES, s->updates);
	name_choice(IDC_MONITORS);
	name_choice(IDC_FAVOURITES);
	name_choice(IDC_BATTERY);
	tick_startup(dialog.startup);
	tick(IDC_SAVER, dialog.saver);
	name_choice(IDC_MINUTES);
	name_choice(IDC_SECONDS);
	name_choice(IDC_FADE);
	name_choice(IDC_SHAPE);
	SendMessageW(control_of(IDC_LOOK_SIZE)->window, TBM_SETPOS, TRUE, s->look.size);
	SendMessageW(control_of(IDC_BRIGHTNESS)->window, TBM_SETPOS, TRUE, s->look.brightness);
	SendMessageW(control_of(IDC_STRENGTH)->window, TBM_SETPOS, TRUE, s->look.strength);
	invalidate(LEFT, 0, ACROSS, HEIGHT);
	RedrawWindow(dialog.scroller, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
	show_choice();
}


/* --- Painting --- */

static COLORREF of_rgba(Rgba c) { return RGB(c.r, c.g, c.b); }

static COLORREF of_number(uint32_t rgb) { return RGB(rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255); }

enum { ONE_LINE = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS };

static void icon(Canvas *canvas, wchar_t which, RECT place, HFONT font, COLORREF color) {
	canvas_text(canvas, (wchar_t[]){which, 0}, place, font, color, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void card(Canvas *canvas, int x, int y, int w, int h, COLORREF color) {
	canvas_round(canvas, x, y, w, h, px(6), dialog.colors.border);
	canvas_round(canvas, x + 1, y + 1, w - 2, h - 2, px(6) - 1, color);
}

/* A title and what it means, at the left of a card. */
static void card_words(Canvas *canvas, int x, int y, int w, const wchar_t *text, const wchar_t *more,
	COLORREF color) {
	const Palette *p = &dialog.colors;
	RECT at = {x + px(16), y, x + w, y + px(CARD_H)};
	if (more) {
		canvas_text(canvas, more, (RECT){at.left, y + px(30), at.right, y + px(50)}, dialog.small,
			color == p->off ? p->off : p->faint, ONE_LINE);
		at.top = y + px(9);
		at.bottom = y + px(30);
	}
	canvas_text(canvas, text, at, dialog.body, color, ONE_LINE);
}

static int text_width(Canvas *canvas, HFONT font, const wchar_t *text) {
	HGDIOBJ was = SelectObject(canvas->dc, font);
	SIZE size = {0};
	GetTextExtentPoint32W(canvas->dc, text, lstrlenW(text), &size);
	SelectObject(canvas->dc, was);
	return size.cx;
}

typedef struct {
	bool hot, down, off, ticked, focus;
} State;

/* What a list offers, and where its choice goes. */
typedef struct {
	const int *values;
	const wchar_t *const *texts;
	int count, *chosen;
} List;

static List list_of(int id) {
	Settings *s = &dialog.settings;
	switch (id) {
	case IDC_MINUTES: return (List){MINUTES, MINUTES_TEXT, MINUTES_COUNT, &s->wallpaper_minutes};
	case IDC_SECONDS: return (List){SECONDS, SECONDS_TEXT, SECONDS_COUNT, &s->saver_seconds};
	case IDC_SHAPE: return (List){SHAPES, SHAPES_TEXT, SAVE_SHAPES_COUNT, &s->save_shape};
	case IDC_MONITORS: return (List){MONITORS_VALUES, MONITORS_TEXT, MONITORS_CHOICES, &dialog.monitors};
	case IDC_HOTKEY: return (List){HOTKEYS, HOTKEYS_TEXT, HOTKEY_CHOICES, &s->hotkey};
	case IDC_BATTERY: return (List){BATTERY, BATTERY_TEXT, BATTERY_CHOICES, &s->battery_waits};
	case IDC_LOCK: return (List){LOCKS, LOCKS_TEXT, LOCK_CHOICES, &s->lock_screen};
	case IDC_TONE: return (List){TONES, TONES_TEXT, TONE_CHOICES, &s->tone};
	case IDC_FAVOURITES: return (List){FAVOURITES_VALUES, FAVOURITES_TEXT, FAVOURITES_CHOICES, &s->favourites};
	default: return (List){FADES, FADES_TEXT, FADES_COUNT, &s->fade_ms};
	}
}

static const wchar_t *choice_of(int id) {
	List list = list_of(id);
	for (int i = 0;; i++)
		if (list.values[i] == *list.chosen) return list.texts[i];
}

/* As Windows has times where the user is. */
static void time_text(int minute, wchar_t text[16]) {
	SYSTEMTIME time = {.wHour = (WORD)(minute / 60), .wMinute = (WORD)(minute % 60)};
	if (!GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &time, NULL, text, 16))
		_snwprintf(text, 16, L"%d:%02d", minute / 60, minute % 60);
}

static int *time_of(int id) { return id == IDC_NIGHT_FROM ? &dialog.settings.night_from : &dialog.settings.night_to; }

static void name_time(int id) {
	wchar_t text[16], name[40];
	time_text(*time_of(id), text);
	_snwprintf(name, ARRAYSIZE(name), id == IDC_NIGHT_FROM ? L"Dim from %ls" : L"Dim until %ls", text);
	SetWindowTextW(control_of(id)->window, name);
	repaint(id);
}

/* There are two of them on the first start. */
static void tick_startup(bool on) {
	tick(IDC_STARTUP, on);
	if (control_of(IDC_STARTUP_FIRST)) tick(IDC_STARTUP_FIRST, on);
}

/* Screen readers get a list's choice with its name. */
static void name_choice(int id) {
	const Control *c = control_of(id);
	wchar_t text[96];
	_snwprintf(text, ARRAYSIZE(text), L"%ls: %ls", c->text, choice_of(id));
	SetWindowTextW(c->window, text);
	InvalidateRect(c->window, NULL, FALSE);
}

static void draw_page(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	int number = control->id - IDC_PAGES;
	if (state.ticked || state.hot)
		canvas_round(c, 0, 0, c->w, c->h, px(5), state.down ? p->card_down : state.ticked ? p->card_hot : p->card);
	if (state.ticked) canvas_round(c, 0, c->h / 4.0, px(3), c->h / 2.0, px(3) / 2.0, p->accent);
	icon(c, PAGES[number].icon, (RECT){px(12), 0, px(36), c->h}, dialog.icons, p->text);
	canvas_text(c, PAGES[number].name, (RECT){px(48), 0, c->w, c->h},
		state.ticked ? dialog.strong : dialog.body, p->text, ONE_LINE);
}

static void draw_button(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	bool main = control->type == T_MAIN && !state.off;
	COLORREF fill = main ? state.down ? p->accent_down : state.hot ? p->accent_hot : p->accent :
		state.down || state.off ? p->card_down : state.hot ? p->card_hot : p->card;
	if (main) canvas_round(c, 0, 0, c->w, c->h, px(5), fill);
	else card(c, 0, 0, c->w, c->h, fill);
	canvas_text(c, control->text, (RECT){0, 0, c->w, c->h}, dialog.body,
		state.off ? p->off : main ? p->on_accent : p->text, DT_CENTER | ONE_LINE);
}

/* Faded, towards what's behind it: the rows from `top` down. */
static void fade(Canvas *c, int top, int rows) {
	const Palette *p = &dialog.colors;
	GdiFlush();
	uint32_t behind = (uint32_t)GetRValue(p->page) << 16 | (uint32_t)GetGValue(p->page) << 8 | GetBValue(p->page);
	for (int i = top * c->w; i < (top + rows) * c->w && i < c->w * c->h; i++)
		c->pixels[i] = ((c->pixels[i] >> 2 & 0x3f3f3f) + (behind >> 1 & 0x7f7f7f) + (behind >> 2 & 0x3f3f3f));
}

static void draw_kind(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	SIZE size = tile_picture_size();
	int number = number_of(control->id), in = px(TILE_IN), w = size.cx, h = size.cy;
	const uint32_t *picture = dialog.pictures[number];
	if (picture && dialog.sizes[number].cx == w && dialog.sizes[number].cy == h)
		canvas_picture(c, picture, in, in, w, h, px(6));
	else canvas_round(c, in, in, w, h, px(6), p->card);
	if (!state.ticked) fade(c, in, h);
	if (state.ticked) canvas_ring(c, in, in, w, h, px(6), px(2), p->accent);
	else canvas_ring(c, in, in, w, h, px(6), 1, state.hot ? p->faint : p->border);
	if (!(dialog.kinds_seen >> number & 1)) {
		RECT mark = {in + px(5), in + h - px(21), in + px(41), in + h - px(5)};
		canvas_round(c, mark.left, mark.top, mark.right - mark.left, mark.bottom - mark.top, px(4), p->accent);
		canvas_text(c, L"New", mark, dialog.small, p->on_accent, DT_CENTER | ONE_LINE);
	}
	canvas_text(c, control->text, (RECT){0, h + 2 * in, c->w, c->h}, dialog.small,
		state.ticked ? p->text : p->faint, DT_CENTER | ONE_LINE);
}

/* The colours that a tile stands for, and how many. */
static int colors_of_tile(int number, COLORREF out[MOST_COLORS]) {
	Rgba made_up[4] = {0};
	int count = number < SET_COUNT ? SETS[number].count : 4;
	const uint32_t *changing = settings_colors(&dialog.settings, number);
	if (number == SET_MADE_UP) pattern_made_up_colors(dialog.seed, made_up);
	for (int i = 0; i < count; i++)
		out[i] = changing ? of_number(changing[i]) : number == SET_MADE_UP ? of_rgba(made_up[i]) : of_number(SETS[number].colors[i]);
	return count;
}

/* Side by side, round at the ends and straight between. */
static void draw_colors(Canvas *c, int x, int y, int w, int h, const COLORREF *colors, int count) {
	for (int i = 0; i < count; i++) {
		int from = x + w * i / count, to = x + w * (i + 1) / count, over = px(4);
		bool first = i == 0, last = i == count - 1;
		canvas_round(c, from, y, to - from, h, first || last ? over : 0, colors[i]);
		if (first) canvas_round(c, to - over, y, over, h, 0, colors[i]);
		if (last) canvas_round(c, from, y, over, h, 0, colors[i]);
	}
}

static void draw_set(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	COLORREF colors[MOST_COLORS];
	int count = colors_of_tile(number_of(control->id), colors);
	int in = px(TILE_IN), bar = in + px(30), w = c->w - 2 * in, h = c->h - 2 * in;
	card(c, in, in, w, h, state.down ? p->card_down : state.hot ? p->card_hot : p->card);
	draw_colors(c, in + px(8), in + px(8), w - 2 * px(8), bar - in - px(4), colors, count);
	if (!state.ticked) fade(c, in, h);
	canvas_text(c, control->text, (RECT){in + px(8), in + px(34), in + w - px(4), in + h - px(2)}, dialog.small,
		state.ticked ? p->text : p->faint, ONE_LINE);
	if (state.ticked) canvas_ring(c, in, in, w, h, px(6), px(2), p->accent);
}

/* How a button is now. */
static State state_of(const Control *control) {
	HWND window = control->window;
	LRESULT now = SendMessageW(window, BM_GETSTATE, 0, 0);
	bool keys = !(SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
	return (State){.hot = now & BST_HOT, .down = now & BST_PUSHED, .off = !IsWindowEnabled(window),
		.ticked = control->type == T_KIND || control->type == T_SET ? tile_on(control->id) :
			SendMessageW(window, BM_GETCHECK, 0, 0) == BST_CHECKED,
		.focus = keys && GetFocus() == window};
}

/* The round mark in a tile's corner, whose button starts at `left`. */
static void draw_mark(Canvas *c, int left, State state) {
	const Palette *p = &dialog.colors;
	int size = px(20), x = left + px(TICK) - px(TILE_IN) - px(22), y = px(TILE_IN) + px(2);
	if (state.ticked) {
		canvas_round(c, x, y, size, size, size / 2.0, state.hot ? p->accent_hot : p->accent);
		icon(c, 0xe73e, (RECT){x, y, x + size, y + size}, dialog.small_icons, p->on_accent);
	} else {
		canvas_round(c, x, y, size, size, size / 2.0, p->page);
		canvas_ring(c, x, y, size, size, size / 2.0, px(2), state.hot ? p->text : p->faint);
	}
	if (state.focus) canvas_ring(c, x - px(3), y - px(3), size + px(6), size + px(6), size / 2.0 + px(3), px(2), p->text);
}

/* The tile that a tick is on, or the tick on a tile. */
static const Control *partner_of(const Control *control) {
	int id = control->id, n = number_of(id);
	return control_of(control->type != T_TICK ? (is_kind(id) ? IDC_KINDS : IDC_SETS) + n :
		(is_kind(id) ? IDC_TRY_KINDS : IDC_TRY_SETS) + n);
}

/* A tile with its tick. The corner belongs to two windows, and Windows lets the tile's paint over
 * the tick's in spite of its region, so both paint the same there. */
static void draw_tile(Canvas *c, const Control *tile, State state, const Control *mark, State mark_state) {
	RECT at, place;
	GetWindowRect(tile->window, &place);
	GetWindowRect(mark->window, &at);
	if (tile->type == T_KIND) draw_kind(c, tile, state);
	else draw_set(c, tile, state);
	if (state.focus) canvas_ring(c, 0, 0, c->w, c->h, px(6), px(2), dialog.colors.text);
	draw_mark(c, at.left - place.left, mark_state);
}

static void draw_tick(Canvas *c, const Control *control, State state) {
	const Control *tile = partner_of(control);
	Canvas whole;
	RECT at, place;
	GetWindowRect(tile->window, &place);
	GetWindowRect(control->window, &at);
	if (!canvas_make(&whole, place.right - place.left, place.bottom - place.top)) return;
	canvas_fill(&whole, dialog.colors.page);
	draw_tile(&whole, tile, state_of(tile), control, state);
	GdiFlush();
	BitBlt(c->dc, 0, 0, c->w, c->h, whole.dc, at.left - place.left, at.top - place.top, SRCCOPY);
	canvas_free(&whole);
}

static void draw_own(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	canvas_fill(c, p->card);
	canvas_round(c, 0, 0, c->w, c->h, px(6), state.hot ? p->text : p->border);
	canvas_round(c, px(1), px(1), c->w - px(2), c->h - px(2), px(5),
		of_number(dialog.settings.own_colors[dialog.own][control->id - IDC_OWN]));
}

static void draw_line(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	COLORREF text = state.off ? p->off : p->text;
	card(c, 0, 0, c->w, c->h, state.off ? p->card : state.down ? p->card_down : state.hot ? p->card_hot : p->card);
	card_words(c, 0, 0, c->w - px(c->w < px(300) ? 104 : 150), control->text, control->more, text);
	RECT end = {c->w - px(40), 0, c->w - px(12), c->h};
	if (control->type == T_CHOICE) {
		canvas_text(c, choice_of(control->id), (RECT){c->w - px(200), 0, c->w - px(44), c->h}, dialog.body,
			text, DT_RIGHT | ONE_LINE);
		icon(c, 0xe70d, end, dialog.small_icons, text);
	} else if (control->type == T_ACTION) {
		icon(c, 0xe76c, end, dialog.small_icons, text);
	} else {
		int w = px(40), h = px(20), x = c->w - w - px(16), y = (c->h - h) / 2;
		COLORREF line = state.off ? p->off : p->faint;
		if (state.ticked) {
			canvas_round(c, x, y, w, h, h / 2.0, state.off ? p->off : p->accent);
			canvas_round(c, x + w - h + px(4), y + px(4), h - px(8), h - px(8), h / 2.0 - px(4), p->on_accent);
		} else {
			canvas_ring(c, x, y, w, h, h / 2.0, px(1), line);
			canvas_round(c, x + px(4), y + px(4), h - px(8), h - px(8), h / 2.0 - px(4), line);
		}
		canvas_text(c, state.ticked ? L"On" : L"Off", (RECT){x - px(50), 0, x - px(10), c->h}, dialog.body,
			text, DT_RIGHT | ONE_LINE);
	}
}

static void draw_pick(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	int number = control->id - IDC_RECENT, w = c->w, h = c->h;
	const uint32_t *picture = dialog.pictures[GALLERY + number];
	if (picture && dialog.sizes[GALLERY + number].cx == w && dialog.sizes[GALLERY + number].cy == h)
		canvas_picture(c, picture, 0, 0, w, h, px(6));
	else canvas_round(c, 0, 0, w, h, px(6), p->card);
	uint64_t seed = dialog.gallery[number];
	if (seed && dialog.desk_known && seeds_alike(seed, dialog.desk_seed)) canvas_ring(c, 0, 0, w, h, px(6), px(2), p->accent);
	else canvas_ring(c, 0, 0, w, h, px(6), 1, state.hot ? p->text : p->border);
}

static bool is_favourite(uint64_t seed) {
	for (int i = RECENT_SHOWN; i < GALLERY_COUNT; i++)
		if (dialog.gallery[i] && seeds_alike(dialog.gallery[i], seed)) return true;
	return false;
}

/* What a press of each would do, for screen readers. */
static void name_hearts(void) {
	const int ids[2] = {IDC_HEART, IDC_DESK_HEART};
	for (int i = 0; i < 2; i++) {
		SetWindowTextW(control_of(ids[i])->window,
			is_favourite(i ? dialog.desk_seed : dialog.seed) ? L"Remove from favourites" : L"Add to favourites");
		repaint(ids[i]);
	}
}

static void draw_heart(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	bool favourite = is_favourite(control->id == IDC_HEART ? dialog.seed : dialog.desk_seed) && !state.off;
	icon(c, favourite ? 0xeb52 : 0xeb51, (RECT){0, 0, c->w, c->h}, dialog.icons,
		state.off ? p->border : favourite ? (state.hot ? p->accent_hot : p->accent) : state.hot ? p->text : p->faint);
}

static void draw_time(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	COLORREF color = state.off ? p->off : p->text;
	wchar_t text[16];
	time_text(*time_of(control->id), text);
	card(c, 0, 0, c->w, c->h, state.off ? p->card : state.down ? p->card_down : state.hot ? p->card_hot : p->card);
	canvas_text(c, control->text, (RECT){px(12), px(9), c->w, px(29)}, dialog.small, state.off ? p->off : p->faint, ONE_LINE);
	canvas_text(c, text, (RECT){px(12), px(28), c->w - px(4), px(50)}, dialog.body, color, ONE_LINE);
	icon(c, 0xe70d, (RECT){c->w - px(24), px(9), c->w - px(8), px(29)}, dialog.small_icons, color);
}

static void draw_check(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	int size = px(18), y = (c->h - size) / 2, x = px(4);
	if (state.ticked) {
		canvas_round(c, x, y, size, size, px(4), state.hot ? p->accent_hot : p->accent);
		icon(c, 0xe73e, (RECT){x, y, x + size, y + size}, dialog.small_icons, p->on_accent);
	} else canvas_ring(c, x, y, size, size, px(4), px(1), state.hot ? p->text : p->faint);
	canvas_text(c, control->text, (RECT){x + size + px(8), 0, c->w, c->h}, dialog.body, p->text, ONE_LINE);
}

static void draw_back(Canvas *c, State state) {
	const Palette *p = &dialog.colors;
	icon(c, 0xe72b, (RECT){0, 0, c->w, c->h}, dialog.icons, state.off ? p->border : state.hot ? p->text : p->faint);
}

/* --- The lists with pictures --- */

/* What's chosen from one of them. */
static int *drop_of(int id) { return id == IDC_FOR ? &dialog.target : id == IDC_MAKE_KIND ? &dialog.make_kind : &dialog.make_set; }

static void drop_text(int id, int value, wchar_t text[64]) {
	if (id != IDC_FOR) {
		_snwprintf(text, 64, L"%hs", value < 0 ? "Random" : id == IDC_MAKE_KIND ? KINDS[value].name : colors_name(value));
		return;
	}
	if (value >= TARGET_ALL) {
		wcscpy(text, value == TARGET_ALL ? L"All monitors" : L"Phone");
		return;
	}
	wchar_t name[24];
	const SIZE size = size_of(&dialog.desk.list[value].at);
	name_place(dialog.desk.list[value].screen.place, name);
	_snwprintf(text, 64, L"%ls  \x00b7  %ld x %ld", *name ? name : L"Monitor", size.cx, size.cy);
}

static SIZE mini_size(void) {
	SIZE tile = tile_picture_size();
	return (SIZE){tile.cx / 2, tile.cy / 2};
}

/* A small picture of a pattern, which is its tile's at half the size, or of a set of colours. False if there's none. */
static bool draw_mini(Canvas *c, int id, int value, int x, int y, double radius) {
	const SIZE size = mini_size(), tile = tile_picture_size();
	if (value < 0 || (id == IDC_MAKE_SET && value == SET_ITS_OWN)) return false;
	if (id == IDC_MAKE_SET) {
		COLORREF colors[MOST_COLORS];
		int count = colors_of_tile(value, colors);
		draw_colors(c, x, y + size.cy / 6, size.cx, size.cy * 2 / 3, colors, count);
		return true;
	}
	const uint32_t *from = dialog.pictures[value];
	uint32_t *half = from && dialog.sizes[value].cx == tile.cx && dialog.sizes[value].cy == tile.cy ?
		malloc((size_t)size.cx * size.cy * 4) : NULL;
	if (!half) return false;
	for (int i = 0; i < size.cx * size.cy; i++) {
		const uint32_t *at = &from[i / size.cx * 2 * tile.cx + i % size.cx * 2];
		const uint32_t part = 0x3f3f3f;
		half[i] = (at[0] >> 2 & part) + (at[1] >> 2 & part) + (at[tile.cx] >> 2 & part) + (at[tile.cx + 1] >> 2 & part);
	}
	canvas_picture(c, half, x, y, size.cx, size.cy, radius);
	free(half);
	return true;
}

static void draw_drop(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	const int id = control->id, value = *drop_of(id);
	const SIZE mini = mini_size();
	wchar_t text[64];
	drop_text(id, value, text);
	card(c, 0, 0, c->w, c->h, state.down ? p->card_down : state.hot ? p->card_hot : p->card);
	icon(c, 0xe70d, (RECT){c->w - px(28), 0, c->w - px(8), c->h}, dialog.small_icons, p->text);
	int x = px(12), y = 0;
	if (id != IDC_FOR) {
		RECT at = {px(8), (c->h - mini.cy) / 2, px(8) + mini.cx, (c->h + mini.cy) / 2};
		if (!draw_mini(c, id, value, at.left, at.top, px(4))) icon(c, value < 0 ? 0xe8b1 : 0xe790, at, dialog.icons, p->faint);
		x = at.right + px(10);
		y = px(24);
		canvas_text(c, control->text, (RECT){x, px(7), c->w - px(28), px(26)}, dialog.small, p->faint, ONE_LINE);
	}
	canvas_text(c, text, (RECT){x, y, c->w - px(28), y ? px(46) : c->h}, dialog.body, p->text, ONE_LINE);
}

/* Whether Skifte uses the pattern that's shown, or its colours. */
static bool in_use(bool kind) {
	return kind ? dialog.settings.kinds >> dialog.shown.kind & 1 : settings_uses(&dialog.settings, dialog.shown.set);
}

/* What's chosen, with the lists' names for screen readers; and the ticks under them, for what's shown. */
static void name_drops(void) {
	static const int ids[] = {IDC_FOR, IDC_MAKE_KIND, IDC_MAKE_SET};
	for (int i = 0; i < 3; i++) {
		const Control *c = control_of(ids[i]);
		wchar_t text[64], name[96];
		drop_text(ids[i], *drop_of(ids[i]), text);
		_snwprintf(name, ARRAYSIZE(name), L"%ls: %ls", c->text, text);
		SetWindowTextW(c->window, name);
		repaint(ids[i]);
	}
	static wchar_t uses[2][40];
	for (int i = 0; i < 2; i++) {
		Control *c = control_of(i ? IDC_USE_SET : IDC_USE_KIND);
		const bool there = dialog.page == P_CREATE && (i == 0 || set_is_offered(dialog.shown.set));
		_snwprintf(uses[i], ARRAYSIZE(uses[i]), L"Use %hs", i ? pattern_colors_name(&dialog.shown) : KINDS[dialog.shown.kind].name);
		c->text = uses[i];
		SetWindowTextW(c->window, uses[i]);
		tick(c->id, in_use(i == 0));
		ShowWindow(c->window, there ? SW_SHOWNA : SW_HIDE);
		repaint(c->id);
	}
	Control *use = control_of(IDC_USE);
	use->text = dialog.desk.count > 1 && dialog.target < TARGET_ALL && (dialog.loaded.one_for_all || dialog.first_run) ?
		L"Set on all monitors" : L"Set as wallpaper";
	SetWindowTextW(use->window, use->text);
	repaint(IDC_USE);
}

/* A picture that fills its place, or a card until it's drawn. */
static void draw_big(Canvas *c, int number, int x, int y, int w, int h, bool any) {
	const SIZE size = big_size(number);
	const uint32_t *picture = any ? dialog.pictures[number] : NULL;
	x += (w - size.cx) / 2;
	y += (h - size.cy) / 2;
	if (picture && dialog.sizes[number].cx == size.cx && dialog.sizes[number].cy == size.cy)
		canvas_picture(c, picture, x, y, size.cx, size.cy, px(8));
	else canvas_round(c, x, y, size.cx, size.cy, px(8), dialog.colors.card);
	if (!any) icon(c, 0xe7f4, (RECT){x, y, x + size.cx, y + size.cy}, dialog.icons, dialog.colors.faint); /* a monitor */
	canvas_ring(c, x, y, size.cx, size.cy, px(8), 1, dialog.colors.border);
}

static void draw_control(HDC dc, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	RECT area;
	GetClientRect(control->window, &area);
	Canvas canvas;
	if (!canvas_make(&canvas, area.right, area.bottom)) return;
	canvas_fill(&canvas, control->x < RAIL ? p->rail : p->page);
	switch (control->type) {
	case T_PAGE: draw_page(&canvas, control, state); break;
	case T_BUTTON:
	case T_MAIN: draw_button(&canvas, control, state); break;
	case T_LINK:
		canvas_text(&canvas, control->text, area, control->id == IDC_LINJAL || control->id == IDC_UPDATE ? dialog.small : dialog.body,
			p->contrast ? p->link : state.hot ? p->accent_hot : p->accent,
			DT_CENTER | ONE_LINE);
		break;
	case T_KIND:
	case T_SET: draw_tile(&canvas, control, state, partner_of(control), state_of(partner_of(control))); break;
	case T_TICK: draw_tick(&canvas, control, state); break;
	case T_OWN: draw_own(&canvas, control, state); break;
	case T_PICK: draw_pick(&canvas, control, state); break;
	case T_HEART: draw_heart(&canvas, control, state); break;
	case T_DROP: draw_drop(&canvas, control, state); break;
	case T_DESK: draw_big(&canvas, DESKTOP, 0, 0, canvas.w, canvas.h, dialog.desk_known); break;
	case T_BACK: draw_back(&canvas, state); break;
	case T_TIME: draw_time(&canvas, control, state); break;
	case T_CHECK: draw_check(&canvas, control, state); break;
	default: draw_line(&canvas, control, state);
	}
	if (state.focus && control->type != T_TICK && control->type != T_KIND && control->type != T_SET)
		canvas_ring(&canvas, 0, 0, canvas.w, canvas.h, px(6), px(2), p->text);
	BitBlt(dc, 0, 0, canvas.w, canvas.h, canvas.dc, 0, 0, SRCCOPY);
	canvas_free(&canvas);
}

/* The bar of a slider, filled up to its thumb, or the thumb. */
static void draw_slider(const NMCUSTOMDRAW *draw) {
	const Palette *p = &dialog.colors;
	HWND slider = draw->hdr.hwndFrom;
	RECT all, thumb, part = draw->rc;
	GetClientRect(slider, &all);
	SendMessageW(slider, TBM_GETTHUMBRECT, 0, (LPARAM)&thumb);
	bool is_thumb = draw->dwItemSpec == TBCD_THUMB;
	if (!is_thumb) part = all;
	Canvas canvas;
	if (!canvas_make(&canvas, part.right - part.left, part.bottom - part.top)) return;
	canvas_fill(&canvas, p->card);
	double middle = (thumb.left + thumb.right) / 2.0 - part.left, y = (thumb.top + thumb.bottom) / 2.0 - part.top;
	double thick = px(4), from = is_thumb ? -thick : px(8), to = canvas.w + (is_thumb ? thick : -px(8));
	canvas_round(&canvas, from, y - thick / 2, to - from, thick, thick / 2, p->off);
	canvas_round(&canvas, from, y - thick / 2, middle - from, thick, thick / 2, p->accent);
	if (is_thumb) {
		bool focus = GetFocus() == slider;
		canvas_round(&canvas, 0, 0, canvas.w, canvas.h, canvas.w / 2.0, focus ? p->text : p->accent);
		canvas_round(&canvas, px(2), px(2), canvas.w - 2 * px(2), canvas.h - 2 * px(2),
			canvas.w / 2.0 - px(2), p->accent);
	}
	BitBlt(draw->hdc, part.left, part.top, canvas.w, canvas.h, canvas.dc, 0, 0, SRCCOPY);
	canvas_free(&canvas);
}

/* What a picture shows, under it. */
static void draw_name(Canvas *c, const Pattern *shown, const wchar_t *before, RECT at) {
	wchar_t text[120];
	int left = shown->left_out;
	_snwprintf(text, ARRAYSIZE(text), L"%ls%hs  \x00b7  %hs%ls", before, KINDS[shown->kind].name, pattern_colors_name(shown),
		left & LEFT_MOTION ? L", not animated" : left & LEFT_FINISH ? L", no finish" :
		left & LEFT_MARGIN ? L", no margin" : L"");
	canvas_text(c, text, at, dialog.small, dialog.colors.faint, DT_CENTER | ONE_LINE);
}

static void draw_desk_name(Canvas *c) {
	const RECT at = {px(52), px(193), px(RAIL - 52), px(215)};
	wchar_t place[32] = L"";
	if (desks_differ()) {
		name_place(dialog.desk.list[dialog.desk_at].screen.place, place);
		wcscat(place, L":  ");
	}
	if (dialog.desk_known) draw_name(c, &dialog.desk_shown, place, at);
	else {
		wcscat(place, L"Not from Skifte");
		canvas_text(c, place, at, dialog.small, dialog.colors.faint, DT_CENTER | ONE_LINE);
	}
}

static void draw_create(Canvas *c) {
	card(c, px(LEFT), px(PREVIEW_Y), px(PREVIEW_W), px(PREVIEW_H), dialog.colors.card_down); /* round one that's narrower */
	draw_big(c, PREVIEW, px(LEFT), px(PREVIEW_Y), px(PREVIEW_W), px(PREVIEW_H), dialog.made);
	if (dialog.made) draw_name(c, &dialog.shown, L"", (RECT){px(LEFT + 36), px(UNDER_Y + 3), px(LEFT + ACROSS - 36), px(UNDER_Y + 25)});
}

/* The cards behind the sliders, and how far each is. */
static void draw_slider_cards(Canvas *c) {
	const int ids[3] = {IDC_LOOK_SIZE, IDC_BRIGHTNESS, IDC_STRENGTH};
	const Look *look = &dialog.settings.look;
	const int values[3] = {look->size, look->brightness, look->strength};
	for (int i = 0; i < 3; i++) {
		const Control *slider = control_of(ids[i]);
		int x = px(LEFT), y = px(slider->y - 18), w = px(ACROSS);
		card(c, x, y, w, px(CARD_H), dialog.colors.card);
		card_words(c, x, y, px(210), slider->text, slider->more, dialog.colors.text);
		wchar_t text[16];
		_snwprintf(text, ARRAYSIZE(text), L"%d%%", values[i]);
		canvas_text(c, text, (RECT){x, y, x + w - px(16), y + px(CARD_H)}, dialog.body, dialog.colors.text,
			DT_RIGHT | ONE_LINE);
	}
}

/* Why nothing can be saved, if it can't. */
static const wchar_t *why_not(void) {
	const Settings *s = &dialog.settings;
	if (!s->kinds) return L"Select at least one pattern.";
	return settings_possible(s) ? NULL : L"Select at least one colour set.";
}

static void paint(void) {
	PAINTSTRUCT painting;
	HDC dc = BeginPaint(dialog.window, &painting);
	const Palette *p = &dialog.colors;
	RECT all;
	GetClientRect(dialog.window, &all);
	Canvas c;
	if (canvas_make(&c, all.right, all.bottom)) {
		canvas_fill(&c, p->page);
		canvas_round(&c, 0, 0, px(RAIL), c.h, 0, p->rail);
		draw_desk_name(&c);
		if (dialog.page == P_CREATE) draw_create(&c);
		canvas_text(&c, PAGES[dialog.page].name, (RECT){px(LEFT), px(16), px(LEFT + 260), px(54)},
			dialog.title, p->text, ONE_LINE);
		const wchar_t *note = why_not();
		if (!note && !dialog.first_run && !settings_has_colors(&dialog.settings)) note = L"Other patterns use a random set.";
		if (note) canvas_text(&c, note, (RECT){px(LEFT), px(HEIGHT - 50), px(LEFT + ACROSS - 240), px(HEIGHT - 18)},
			dialog.small, p->text, ONE_LINE);
		if (dialog.page == P_ADVANCED) draw_slider_cards(&c);
		if (dialog.page == P_PATTERNS || dialog.page == P_COLORS || dialog.page == P_GALLERY) {
			canvas_text(&c, dialog.page == P_GALLERY ? L"Click to open in Create, right-click for more." :
				L"Click the ones you want to use. Right-click to open one in Create.",
				(RECT){px(LEFT), px(52), px(LEFT + ACROSS), px(72)}, dialog.small, p->faint, ONE_LINE);
			canvas_round(&c, px(LEFT), px(VIEW_BOTTOM), px(ACROSS), px(1), 0, p->border);
		}
		BitBlt(dc, 0, 0, c.w, c.h, c.dc, 0, 0, SRCCOPY);
		canvas_free(&c);
	}
	EndPaint(dialog.window, &painting);
}

/* --- The part of a page that scrolls --- */

#define SCROLL_CLASS L"SkifteScroll"

static bool scrolls(int page) { return page == P_PATTERNS || page == P_COLORS || page == P_GALLERY; }

static int view_h(void) { return px(VIEW_BOTTOM - VIEW_TOP); }

static int scroll_most(int page) {
	int most = px(dialog.tall[page]) - view_h();
	return most > 0 ? most : 0;
}

static void place(const Control *c) {
	int x = px(c->x), y = px(c->y);
	if (c->scrolls) {
		x = px(c->x - RAIL);
		y = px(c->y - VIEW_TOP) - dialog.scroll[c->page];
	}
	SetWindowPos(c->window, NULL, x, y, px(c->w), px(c->h), SWP_NOZORDER | SWP_NOACTIVATE);
}

/* Whether a control of the page that's shown can be seen, or some of it. */
static bool is_in_view(int id) {
	const Control *c = control_of(id);
	if (!c || c->page != dialog.page) return false;
	int y = px(c->y - VIEW_TOP) - dialog.scroll[c->page];
	return y + px(c->h) > 0 && y < view_h();
}

static void scroll_to(int value) {
	int page = dialog.page, most = scroll_most(page);
	if (value > most) value = most;
	if (value < 0) value = 0;
	if (value == dialog.scroll[page]) return;
	/* What's on the screen moves, and only what comes into view is painted, once there's nothing else to
	 * do: a touchpad sends many small steps. The scroll bar stays where it is. */
	RECT rest, bar;
	GetClientRect(dialog.scroller, &rest);
	bar = rest;
	bar.left = rest.right -= px(20);
	ScrollWindowEx(dialog.scroller, 0, dialog.scroll[page] - value, NULL, &rest, NULL, NULL, SW_SCROLLCHILDREN | SW_INVALIDATE);
	InvalidateRect(dialog.scroller, &bar, FALSE);
	dialog.scroll[page] = value;
	if (page == P_GALLERY) want_more_gallery();
}

static void scroll_by(int pixels) {
	if (scrolls(dialog.page)) scroll_to(dialog.scroll[dialog.page] + pixels);
}

/* A touchpad turns the wheel by less than a pixel at times: what's left counts with the next. */
static void on_wheel(WPARAM w) {
	static int left;
	left -= GET_WHEEL_DELTA_WPARAM(w) * px(60);
	scroll_by(left / WHEEL_DELTA);
	left %= WHEEL_DELTA;
}

/* Brings a control that has the focus into view, with its group's heading if that fits. */
static void show_control(int id) {
	const Control *c = control_of(id);
	/* Not for a click, which the tile moving from under the mouse would lose. */
	if (!c || !c->scrolls || c->page != dialog.page || GetKeyState(VK_LBUTTON) < 0) return;
	int top = px(c->y - VIEW_TOP), bottom = top + px(c->h), now = dialog.scroll[c->page];
	if (top - px(8) < now) scroll_to(top - px(44));
	else if (bottom + px(8) > now + view_h()) scroll_to(bottom + px(12) - view_h());
}

/* The thumb of the scroll bar. False if there's nothing to scroll. */
static bool scroll_thumb(RECT *thumb) {
	int most = scroll_most(dialog.page);
	if (!scrolls(dialog.page) || !most) return false;
	RECT all;
	GetClientRect(dialog.scroller, &all);
	int view = all.bottom, h = MulDiv(view, view, view + most);
	if (h < px(32)) h = px(32);
	int y = MulDiv(dialog.scroll[dialog.page], view - h, most);
	*thumb = (RECT){all.right - px(12), y, all.right - px(6), y + h};
	return true;
}

/* A heading of the part that scrolls, with how many there are. */
static void draw_heading(Canvas *c, int y, const wchar_t *text, int count) {
	const Palette *p = &dialog.colors;
	int x = px(LEFT - RAIL), w = text_width(c, dialog.strong, text);
	canvas_text(c, text, (RECT){x, y, x + w + 1, y + px(28)}, dialog.strong, p->text, ONE_LINE);
	if (!count) return;
	wchar_t number[16];
	_snwprintf(number, ARRAYSIZE(number), L"\x00b7  %d", count);
	canvas_text(c, number, (RECT){x + w + px(8), y, x + w + px(80), y + px(28)}, dialog.body, p->faint, ONE_LINE);
}

static int favourites_shown(void) {
	int count = 0;
	while (count < FAVOURITES_MOST && dialog.gallery[RECENT_SHOWN + count]) count++;
	return count;
}

static void draw_gallery_words(Canvas *c, int top) {
	const Palette *p = &dialog.colors;
	int x = px(LEFT - RAIL), recent = top + px(RECENT_Y - VIEW_TOP), favourites = top + px(FAVOURITES_Y + dialog.gallery_shift - VIEW_TOP);
	draw_heading(c, recent - px(30), L"Recent", 0);
	draw_heading(c, favourites - px(30), L"Favourites", favourites_shown());
	if (!dialog.gallery[0])
		canvas_text(c, L"No recent wallpapers.", (RECT){x, recent, x + px(ACROSS), recent + px(PICK_H)}, dialog.body, p->faint, ONE_LINE);
	if (!favourites_shown())
		canvas_text(c, L"No favourites yet. Click the heart under a wallpaper to add one.",
			(RECT){x, favourites, x + px(ACROSS), favourites + px(PICK_H)}, dialog.body, p->faint, DT_WORDBREAK);
}

static void paint_scroller(HWND window) {
	PAINTSTRUCT painting;
	HDC dc = BeginPaint(window, &painting);
	const Palette *p = &dialog.colors;
	RECT all;
	GetClientRect(window, &all);
	Canvas c;
	if (canvas_make(&c, all.right, all.bottom)) {
		canvas_fill(&c, p->page);
		int top = -dialog.scroll[dialog.page], x = px(LEFT - RAIL);
		for (int g = 0; g < GROUP_COUNT; g++) {
			if ((g < GROUP_SETS ? P_PATTERNS : P_COLORS) != dialog.page) continue;
			draw_heading(&c, top + px(dialog.group_y[g] - VIEW_TOP), GROUP_NAMES[g], dialog.group_count[g]);
		}
		if (dialog.page == P_GALLERY) draw_gallery_words(&c, top);
		if (dialog.page == P_COLORS) {
			int y = top + px(dialog.own_y - VIEW_TOP);
			wchar_t own[24];
			_snwprintf(own, ARRAYSIZE(own), L"%hs", colors_name(set_of_own(dialog.own)));
			card(&c, x, y, px(ACROSS), px(CARD_H), p->card);
			card_words(&c, x, y, px(260), own, L"Click a colour to change it", p->text);
		}
		RECT thumb;
		if (scroll_thumb(&thumb))
			canvas_round(&c, thumb.left, thumb.top, thumb.right - thumb.left, thumb.bottom - thumb.top,
				(thumb.right - thumb.left) / 2.0, GetCapture() == window ? p->faint : p->off);
		BitBlt(dc, 0, 0, c.w, c.h, c.dc, 0, 0, SRCCOPY);
		canvas_free(&c);
	}
	EndPaint(window, &painting);
}

static LRESULT custom_draw(const NMCUSTOMDRAW *draw);
static void on_command(int id, int code);

static LRESULT CALLBACK on_scroller(HWND window, UINT message, WPARAM w, LPARAM l) {
	int x = (short)LOWORD(l), y = (short)HIWORD(l);
	RECT thumb;
	switch (message) {
	case WM_PAINT: paint_scroller(window); return 0;
	case WM_ERASEBKGND: return 1;
	case WM_CTLCOLORBTN: return (LRESULT)dialog.page_brush;
	case WM_NOTIFY:
		if (((NMHDR *)l)->code == NM_CUSTOMDRAW) return custom_draw((const NMCUSTOMDRAW *)l);
		break;
	case WM_COMMAND: on_command(LOWORD(w), HIWORD(w)); return 0;
	case WM_MOUSEWHEEL: on_wheel(w); return 0;
	case WM_LBUTTONDOWN:
		if (!scroll_thumb(&thumb) || x < thumb.left - px(6)) return 0;
		if (y >= thumb.top && y < thumb.bottom) {
			dialog.drag_y = y;
			dialog.drag_scroll = dialog.scroll[dialog.page];
			SetCapture(window);
			InvalidateRect(window, NULL, FALSE);
		} else scroll_by(y < thumb.top ? -view_h() * 9 / 10 : view_h() * 9 / 10);
		return 0;
	case WM_MOUSEMOVE:
		if (GetCapture() == window && scroll_thumb(&thumb)) {
			int room = view_h() - (thumb.bottom - thumb.top);
			if (room > 0) scroll_to(dialog.drag_scroll + MulDiv(y - dialog.drag_y, scroll_most(dialog.page), room));
		}
		return 0;
	case WM_LBUTTONUP:
	case WM_CAPTURECHANGED:
		if (message == WM_LBUTTONUP) ReleaseCapture();
		InvalidateRect(window, NULL, FALSE);
		return 0;
	}
	return DefWindowProcW(window, message, w, l);
}

/* --- Making the window --- */

static void add(int id, enum Type type, int page, int x, int y, int w, int h, const wchar_t *text,
	const wchar_t *more) {
	if (dialog.count == MOST_CONTROLS) return;
	bool ticks = type == T_TICK || type == T_SWITCH || type == T_CHECK, scrolling = scrolls(page);
	DWORD style = WS_CHILD | (type == T_PAGE ? BS_AUTORADIOBUTTON : ticks ? BS_AUTOCHECKBOX :
		id == IDOK ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
	if (type == T_SLIDER) style = WS_CHILD | TBS_HORZ | TBS_NOTICKS | TBS_FIXEDLENGTH;
	/* A tile's tick says it all. */
	if ((type != T_PAGE || id == IDC_PAGES) && type != T_KIND && type != T_SET) style |= WS_TABSTOP | WS_GROUP;
	/* To hear of double clicks, and of the focus coming, to scroll to it. */
	if (scrolling || type == T_PICK) style |= BS_NOTIFY;
	HWND window = CreateWindowExW(0, type == T_SLIDER ? TRACKBAR_CLASSW : L"BUTTON", text, style, 0, 0, 0, 0,
		scrolling ? dialog.scroller : dialog.window, (HMENU)(INT_PTR)id, dialog.instance, NULL);
	dialog.controls[dialog.count++] = (Control){id, type, page, x, y, w, h, text, more, window, scrolling};
}

static void add_slider(int id, int y, const wchar_t *text, const wchar_t *more, int least, int most) {
	/* A slider is called by the words before it, so these are there, but with no size: they're painted. */
	CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, dialog.window, NULL, dialog.instance, NULL);
	add(id, T_SLIDER, P_ADVANCED, LEFT + 218, y + 18, 186, 32, text, more);
	HWND window = control_of(id)->window;
	SendMessageW(window, TBM_SETRANGE, FALSE, MAKELPARAM(least, most));
	SendMessageW(window, TBM_SETPAGESIZE, 0, 10);
	SendMessageW(window, TBM_SETLINESIZE, 0, 5);
}

static const wchar_t *wide(const char *name, int number) {
	static wchar_t names[KIND_COUNT + SET_NUMBERS][24];
	_snwprintf(names[number], 24, L"%hs", name);
	return names[number];
}

/* What screen readers say of a tick. */
static const wchar_t *use(const wchar_t *name, int number) {
	static wchar_t names[KIND_COUNT + SET_NUMBERS][40];
	_snwprintf(names[number], 40, L"Use %ls", name);
	return names[number];
}

/* There's one for each group, so screen readers are told which. */
static void add_group_link(int id, int group, int x, int w, const wchar_t *text, const wchar_t *does) {
	add(id + group, T_LINK, group < GROUP_SETS ? P_PATTERNS : P_COLORS, x, dialog.group_y[group], w, 28, text, NULL);
	wchar_t name[48];
	_snwprintf(name, ARRAYSIZE(name), L"%ls %ls", does, GROUP_NAMES[group]);
	SetWindowTextW(control_of(id + group)->window, name);
}

/* A group's heading, with what chooses its tiles; gives where they start. */
static int add_group(int group, int y) {
	const int right = LEFT + TILES * TILE_STEP - (TILE_STEP - TILE_W);
	dialog.group_y[group] = y;
	if (group < GROUP_SETS) add_group_link(IDC_GROUP_ONLY, group, right - 254, 90, L"Only these", L"Only");
	add_group_link(IDC_GROUP_ALL, group, right - 154, 84, L"Select all", L"Select all");
	add_group_link(IDC_GROUP_NONE, group, right - 64, 64, L"Clear", L"Clear");
	return y + 34;
}

/* A tile, and the tick in its corner. */
static void add_tile(int id, int tick_id, enum Type type, int page, int at, int top, int h, const wchar_t *name,
	int number) {
	int x = LEFT + at % TILES * TILE_STEP, y = top + at / TILES * (h + 8);
	add(id, type, page, x, y, TILE_W, h, name, NULL);
	add(tick_id, T_TICK, page, x + TILE_W - TICK, y, TICK, TICK, use(name, number), NULL);
}

/* In the order that the Tab key goes through them. */
static void add_all(void) {
	add(IDC_DESK, T_DESK, P_ALWAYS, 16, 16, DESK_W, DESK_H, L"Show the next monitor", NULL);
	add(IDC_DESK_BACK, T_BACK, P_ALWAYS, 20, 190, 30, 28, L"Previous wallpaper", NULL);
	add(IDC_DESK_HEART, T_HEART, P_ALWAYS, RAIL - 50, 190, 30, 28, L"Add to favourites", NULL);
	add(IDC_DESK_NEXT, T_BUTTON, P_ALWAYS, 16, 222, DESK_W, 32, L"Next wallpaper", NULL);
	for (int i = 0; i < PAGE_COUNT; i++)
		add(IDC_PAGES + i, T_PAGE, P_ALWAYS, 12, 268 + i * 36, RAIL - 24, 34, PAGES[i].name, NULL);
	add(IDC_LINJAL, T_LINK, P_ALWAYS, 12, HEIGHT - 60, RAIL - 24, 28,
		L"Patterns from Linjal by Leon San Jos\x00e9 Larsson", NULL);

	char version[VERSION_ROOM];
	static wchar_t about[64];
	if (update_known(version)) _snwprintf(about, ARRAYSIZE(about), APP_NAME L" " APP_VERSION L"  \x00b7  Get %hs", version);
	else wcscpy(about, APP_NAME L" " APP_VERSION L"  \x00b7  What's new");
	add(IDC_UPDATE, T_LINK, P_ALWAYS, 12, HEIGHT - 32, RAIL - 24, 20, about, NULL);

	const int right = LEFT + ACROSS;
	/* The pages that scroll, a group at a time; Tab goes to each tile's tick. */
	dialog.scroller = CreateWindowExW(WS_EX_CONTROLPARENT, SCROLL_CLASS, NULL, WS_CHILD | WS_CLIPCHILDREN,
		0, 0, 0, 0, dialog.window, NULL, dialog.instance, NULL);
	int y = VIEW_TOP + 4;
	for (int style = 0; style < STYLE_COUNT; style++) {
		int top = add_group(style, y), at = 0;
		for (int i = 0; i < KIND_COUNT; i++) {
			enum Kind kind = KIND_ORDER[i];
			if (KINDS[kind].style != (enum Style)style) continue;
			add_tile(IDC_TRY_KINDS + kind, IDC_KINDS + kind, T_KIND, P_PATTERNS, at++, top, KIND_H,
				wide(KINDS[kind].name, kind), kind);
		}
		dialog.group_count[style] = at;
		y = top + (at + TILES - 1) / TILES * (KIND_H + 8) + 14;
	}
	dialog.tall[P_PATTERNS] = y - VIEW_TOP;

	add(IDC_TONE, T_CHOICE, P_COLORS, LEFT, VIEW_TOP + 4, ACROSS, CARD_H, L"Light or dark wallpapers",
		L"Which ones Skifte picks");
	add(IDC_ITS_OWN, T_SWITCH, P_COLORS, LEFT, VIEW_TOP + 4 + CARD_H + 8, ACROSS, CARD_H, L"Always use patterns' own colours",
		L"Even if you turn off some colour sets");
	y = add_group(GROUP_SETS, VIEW_TOP + 4 + 2 * (CARD_H + 8) + 6);
	for (int i = 0; i < SET_COUNT; i++)
		add_tile(IDC_TRY_SETS + i, IDC_SETS + i, T_SET, P_COLORS, i, y, SET_H, wide(SETS[i].name, KIND_COUNT + i),
			KIND_COUNT + i);
	dialog.group_count[GROUP_SETS] = SET_COUNT;
	y = add_group(GROUP_YOURS, y + (SET_COUNT + TILES - 1) / TILES * (SET_H + 8) + 14);
	int yours[OWN_COUNT + 2], count = 0;
	for (int i = 0; i < OWN_COUNT; i++) yours[count++] = set_of_own(i);
	yours[count++] = SET_MADE_UP;
	yours[count++] = SET_ACCENT;
	for (int i = 0; i < count; i++)
		add_tile(IDC_TRY_SETS + yours[i], IDC_SETS + yours[i], T_SET, P_COLORS, i, y, SET_H,
			wide(colors_name(yours[i]), KIND_COUNT + yours[i]), KIND_COUNT + yours[i]);
	dialog.group_count[GROUP_YOURS] = count;
	dialog.own_y = y + (count + TILES - 1) / TILES * (SET_H + 8) + 4;
	static const wchar_t *const own[4] = {L"Background", L"Second colour", L"Third colour", L"Fourth colour"};
	for (int i = 0; i < 4; i++)
		add(IDC_OWN + i, T_OWN, P_COLORS, right - 196 + i * 46, dialog.own_y + 11, 38, 38, own[i], NULL);
	add(IDC_OWN_PICTURE, T_ACTION, P_COLORS, LEFT, dialog.own_y + CARD_H + 8, ACROSS, CARD_H, L"Get colours from a picture...",
		L"Replaces the four colours above");
	dialog.tall[P_COLORS] = dialog.own_y + 2 * (CARD_H + 8) + 6 - VIEW_TOP;

	add(IDC_FOR, T_DROP, P_CREATE, right - 236, 16, 236, 34, L"Create for", NULL);
	add(IDC_BACK, T_BACK, P_CREATE, LEFT, UNDER_Y, 30, 28, L"Previous preview", NULL);
	add(IDC_HEART, T_HEART, P_CREATE, right - 30, UNDER_Y, 30, 28, L"Add to favourites", NULL);
	add(IDC_MAKE_KIND, T_DROP, P_CREATE, LEFT, DROP_Y, DROP_W, DROP_H, L"Pattern", NULL);
	add(IDC_MAKE_SET, T_DROP, P_CREATE, right - DROP_W, DROP_Y, DROP_W, DROP_H, L"Colours", NULL);
	add(IDC_USE_KIND, T_CHECK, P_CREATE, LEFT, DROP_Y + DROP_H + 4, DROP_W, 28, L"Use", NULL);
	add(IDC_USE_SET, T_CHECK, P_CREATE, right - DROP_W, DROP_Y + DROP_H + 4, DROP_W, 28, L"Use", NULL);
	add(IDC_GENERATE, T_MAIN, P_CREATE, LEFT, DROP_Y + DROP_H + 42, THIRD, 32, L"Generate", NULL);
	add(IDC_USE, T_BUTTON, P_CREATE, LEFT + THIRD + 10, DROP_Y + DROP_H + 42, THIRD, 32, L"Set as wallpaper", NULL);
	add(IDC_SAVE_PICTURE, T_BUTTON, P_CREATE, right - THIRD, DROP_Y + DROP_H + 42, THIRD, 32, L"Save picture", NULL);

	/* Seven, so a little closer together. */
	const int step = CARD_H + 4;
	add(IDC_MINUTES, T_CHOICE, P_SCHEDULE, LEFT, 72, ACROSS, CARD_H, L"Change wallpaper every", NULL);
	add(IDC_MONITORS, T_CHOICE, P_SCHEDULE, LEFT, 72 + step, ACROSS, CARD_H, L"Multiple monitors",
		L"Span all shows one picture across them");
	add(IDC_DESKTOPS, T_SWITCH, P_SCHEDULE, LEFT, 72 + 2 * step, ACROSS, CARD_H, L"Same on all virtual desktops",
		L"Replaces wallpapers set for a single desktop");
	add(IDC_BATTERY, T_CHOICE, P_SCHEDULE, LEFT, 72 + 3 * step, ACROSS, CARD_H, L"Pause to save power",
		L"Stops changing the wallpaper");
	add(IDC_STARTUP, T_SWITCH, P_SCHEDULE, LEFT, 72 + 4 * step, ACROSS, CARD_H, L"Start when I sign in", NULL);
	add(IDC_LOCK, T_CHOICE, P_SCHEDULE, LEFT, 72 + 5 * step, ACROSS, CARD_H, L"Lock screen",
		L"Changes with the wallpaper");
	static wchar_t taken[PATH_ROOM];
	store_get(L"state", L"hotkey-taken", taken);
	add(IDC_HOTKEY, T_CHOICE, P_SCHEDULE, LEFT, 72 + 6 * step, ACROSS, CARD_H, L"Next wallpaper shortcut",
		*taken ? L"Already used by another app" : L"Works in any app");

	add(IDC_SAVER, T_SWITCH, P_SAVER, LEFT, 72, ACROSS, CARD_H, L"Use as screensaver",
		L"Needs administrator approval");
	add(IDC_SECONDS, T_CHOICE, P_SAVER, LEFT, 140, ACROSS, CARD_H, L"Change pattern every", NULL);
	add(IDC_FADE, T_CHOICE, P_SAVER, LEFT, 208, ACROSS, CARD_H, L"Fade between patterns", NULL);
	add(IDC_WAIT_TIME, T_ACTION, P_SAVER, LEFT, 276, ACROSS, CARD_H, L"Screensaver settings",
		L"Set when it starts, in Windows");
	add(IDC_TRY_SAVER, T_ACTION, P_SAVER, LEFT, 344, ACROSS, CARD_H, L"Preview screensaver", L"Uses your saved settings");
	add(IDC_SAVER_SPAN, T_SWITCH, P_SAVER, LEFT, 412, ACROSS, CARD_H, L"Span all monitors",
		L"Shows one picture across them");

	static wchar_t recent[RECENT_SHOWN][20];
	for (int i = 0; i < RECENT_SHOWN; i++) {
		_snwprintf(recent[i], ARRAYSIZE(recent[i]), L"Recent %d", i + 1);
		add(IDC_RECENT + i, T_PICK, P_GALLERY, LEFT + i % PICKS * (PICK_W + 8), RECENT_Y + i / PICKS * (PICK_H + 8), PICK_W, PICK_H,
			recent[i], NULL);
	}
	add(IDC_FAVOURITES, T_CHOICE, P_GALLERY, LEFT, GALLERY_CARDS_Y, ACROSS, CARD_H, L"Show favourites again",
		L"Instead of a new pattern");
	add(IDC_OPEN_LINK, T_ACTION, P_GALLERY, LEFT, GALLERY_CARDS_Y + CARD_H + 8, ACROSS, CARD_H, L"Open copied Linjal link",
		L"Opens it in Create");
	/* The favourites' own are made when there are some, and come after these to the Tab key. */
	dialog.tall[P_GALLERY] = FAVOURITES_Y + PICK_H + 14 - VIEW_TOP;

	/* Seven here too. */
	add_slider(IDC_LOOK_SIZE, 72, L"Pattern size", L"Smaller or larger shapes", SIZE_LEAST, SIZE_MOST);
	add_slider(IDC_BRIGHTNESS, 72 + step, L"Brightness", L"Dims the wallpaper", BRIGHTNESS_LEAST,
		BRIGHTNESS_MOST);
	add_slider(IDC_STRENGTH, 72 + 2 * step, L"Colour strength", L"Less or more colourful", STRENGTH_LEAST, STRENGTH_MOST);
	add(IDC_USUAL, T_LINK, P_ADVANCED, right - 110, 22, 110, 28, L"Reset sliders", NULL);
	const int time_w = 104;
	add(IDC_NIGHT, T_SWITCH, P_ADVANCED, LEFT, 72 + 3 * step, ACROSS - 2 * (time_w + 8), CARD_H, L"Dim at night",
		L"Between these times");
	add(IDC_NIGHT_FROM, T_TIME, P_ADVANCED, right - 2 * time_w - 8, 72 + 3 * step, time_w, CARD_H, L"From", NULL);
	add(IDC_NIGHT_TO, T_TIME, P_ADVANCED, right - time_w, 72 + 3 * step, time_w, CARD_H, L"Until", NULL);
	add(IDC_SHAPE, T_CHOICE, P_ADVANCED, LEFT, 72 + 4 * step, ACROSS, CARD_H, L"Saved picture size",
		L"Used by Save picture");
	add(IDC_UPDATES, T_SWITCH, P_ADVANCED, LEFT, 72 + 5 * step, ACROSS, CARD_H, L"Check for updates",
		L"Once a week, on GitHub");
	add(IDC_REMOVE, T_ACTION, P_ADVANCED, LEFT, 72 + 6 * step, ACROSS, CARD_H, L"Remove Skifte...",
		L"Restores your previous wallpaper");

	/* On the first start this is asked where it can't be missed: without it Skifte is gone after a restart. */
	if (dialog.first_run)
		add(IDC_STARTUP_FIRST, T_CHECK, P_ALWAYS, LEFT, HEIGHT - 50, 200, 32, L"Start when I sign in", NULL);
	add(IDOK, T_MAIN, P_ALWAYS, right - 228, HEIGHT - 50, 110, 32, L"Save", NULL);
	add(IDCANCEL, T_BUTTON, P_ALWAYS, right - 110, HEIGHT - 50, 110, 32, dialog.first_run ? L"Cancel" : L"Close", NULL);
}

/* Room for a second row of what was shown, once there is one. */
static void shift_gallery(int shift) {
	int by = shift - dialog.gallery_shift;
	dialog.gallery_shift = shift;
	for (int i = 0; by && i < dialog.count; i++) {
		Control *c = &dialog.controls[i];
		if (c->page == P_GALLERY && !(c->id >= IDC_RECENT && c->id < IDC_RECENT + RECENT_SHOWN)) c->y += by;
	}
}

/* As many buttons as there are favourites; those once made stay. */
static void make_favourites(int count) {
	static wchar_t names[FAVOURITES_MOST][16];
	static int made;
	for (; made < count; made++) {
		_snwprintf(names[made], ARRAYSIZE(names[made]), L"Favourite %d", made + 1);
		add(IDC_RECENT + RECENT_SHOWN + made, T_PICK, P_GALLERY, LEFT + made % PICKS * (PICK_W + 8),
			FAVOURITES_Y + dialog.gallery_shift + made / PICKS * (PICK_H + 8), PICK_W, PICK_H, names[made], NULL);
	}
	int rows = count ? (count + PICKS - 1) / PICKS : 1, page = P_GALLERY;
	dialog.tall[page] = FAVOURITES_Y + dialog.gallery_shift + rows * (PICK_H + 8) + 6 - VIEW_TOP;
	if (dialog.scroll[page] > scroll_most(page)) dialog.scroll[page] = scroll_most(page);
}

static void make(void);

static void show_page(int page) {
	dialog.page = page;
	for (int i = 0; i < PAGE_COUNT; i++) tick(IDC_PAGES + i, i == page);
	for (int i = 0; i < dialog.count; i++) {
		const Control *c = &dialog.controls[i];
		bool empty = c->type == T_PICK && !dialog.gallery[c->id - IDC_RECENT];
		if (c->page == page && c->scrolls) place(c);
		ShowWindow(c->window, (c->page == P_ALWAYS || c->page == page) && !empty ? SW_SHOWNA : SW_HIDE);
	}
	show_startup_first();
	ShowWindow(dialog.scroller, scrolls(page) ? SW_SHOWNA : SW_HIDE);
	InvalidateRect(dialog.scroller, NULL, FALSE);
	invalidate(RAIL, 0, WIDTH - RAIL, HEIGHT);
	if (page == P_GALLERY) want_more_gallery();
	if (page == P_CREATE && !dialog.made) make();
	name_drops();
}

static void free_looks(void) {
	HGDIOBJ objects[] = {dialog.page_brush, dialog.card_brush, dialog.body, dialog.strong, dialog.title,
		dialog.small, dialog.icons, dialog.small_icons};
	for (int i = 0; i < (int)ARRAYSIZE(objects); i++)
		if (objects[i]) DeleteObject(objects[i]);
}

/* Takes the colours from Windows and the sizes from the monitor. */
static void take_looks(void) {
	free_looks();
	dialog.colors = ui_palette();
	dialog.page_brush = CreateSolidBrush(dialog.colors.page);
	dialog.card_brush = CreateSolidBrush(dialog.colors.card);
	dialog.body = ui_font(px(14), FW_NORMAL);
	dialog.strong = ui_font(px(14), FW_SEMIBOLD);
	dialog.title = ui_font(px(26), FW_SEMIBOLD);
	dialog.small = ui_font(px(12), FW_NORMAL);
	dialog.icons = ui_icon_font(px(16));
	dialog.small_icons = ui_icon_font(px(12));
	ui_title_bar(dialog.window, &dialog.colors);
	SetWindowPos(dialog.scroller, NULL, px(RAIL), px(VIEW_TOP), px(WIDTH - RAIL), view_h(), SWP_NOZORDER | SWP_NOACTIVATE);
	for (int i = 0; i < PAGE_COUNT; i++) {
		int most = scroll_most(i);
		if (dialog.scroll[i] > most) dialog.scroll[i] = most;
	}
	for (int i = 0; i < dialog.count; i++) {
		const Control *c = &dialog.controls[i];
		place(c);
		if (c->type == T_SLIDER) SendMessageW(c->window, TBM_SETTHUMBLENGTH, (WPARAM)px(20), 0);
		if (c->type == T_KIND || c->type == T_SET) {
			/* Without the corner, so that clicks there are the tick's. */
			int w = px(c->w);
			HRGN all = CreateRectRgn(0, 0, w, px(c->h)),
				corner = CreateRectRgn(px(c->x + c->w - TICK - RAIL) - px(c->x - RAIL), 0, w, px(TICK));
			CombineRgn(all, all, corner, RGN_DIFF);
			DeleteObject(corner);
			SetWindowRgn(c->window, all, TRUE);
		}
	}
	RedrawWindow(dialog.window, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

/* How large text is to be, in percent, as Windows' accessibility settings have it. */
static int text_scale(void) {
	DWORD scale = 100, size = sizeof scale;
	RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Accessibility", L"TextScaleFactor", RRF_RT_REG_DWORD, NULL, &scale, &size);
	return scale < 100 ? 100 : scale > 225 ? 225 : (int)scale;
}

/* Sizes the window for its monitor, and puts it where Windows says or else in the middle. */
static void place_window(int dpi, const RECT *place) {
	MONITORINFO monitor = {.cbSize = sizeof monitor};
	/* The whole window grows with the text, or that wouldn't fit. */
	dialog.text_scale = text_scale();
	dpi = MulDiv(dpi, dialog.text_scale, 100);
	GetMonitorInfoW(place ? MonitorFromRect(place, MONITOR_DEFAULTTONEAREST) :
		MonitorFromWindow(dialog.window, MONITOR_DEFAULTTONEAREST), &monitor);
	RECT work = monitor.rcWork;
	/* Smaller than the monitor's scale asks for if it wouldn't fit. The frame stays as large. */
	RECT frame = {0, 0, 0, 0};
	AdjustWindowRectExForDpi(&frame, (DWORD)GetWindowLongPtrW(dialog.window, GWL_STYLE), FALSE,
		(DWORD)GetWindowLongPtrW(dialog.window, GWL_EXSTYLE), GetDpiForWindow(dialog.window));
	int tall = (work.bottom - work.top - (frame.bottom - frame.top)) * 96 / HEIGHT;
	int across = (work.right - work.left - (frame.right - frame.left)) * 96 / WIDTH;
	if (dpi > tall) dpi = tall;
	if (dpi > across) dpi = across;
	dialog.dpi = dpi;
	RECT size = {frame.left, frame.top, frame.right + px(WIDTH), frame.bottom + px(HEIGHT)};
	int w = size.right - size.left, h = size.bottom - size.top;
	int x = place ? place->left : (work.left + work.right - w) / 2;
	int y = place ? place->top : (work.top + work.bottom - h) / 2;
	SetWindowPos(dialog.window, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
	take_looks();
}

static void describe_one(int id, const wchar_t *more) {
	Control *c = control_of(id);
	if (c->more && wcscmp(c->more, more) == 0) return;
	c->more = more;
	repaint(id);
}

/* The second lines that say how things are. */
static void describe(void) {
	static wchar_t wait[96];
	UINT seconds = 0;
	const Settings *s = &dialog.settings;
	describe_one(IDC_MINUTES, store_load().paused && s->wallpaper_minutes == dialog.minutes_before ?
		L"Paused. Choose another time to resume" : L"Timed to the clock");
	if (s->hotkey != dialog.loaded.hotkey)
		describe_one(IDC_HOTKEY, s->hotkey == HOTKEY_N ? L"OneNote may also use this shortcut" : L"Works in any app");
	describe_one(IDC_FAVOURITES, favourites_shown() ? L"Instead of a new pattern" : L"No favourites yet");
	SystemParametersInfoW(SPI_GETSCREENSAVETIMEOUT, 0, &seconds, 0);
	if (dialog.saver_before && seconds) {
		_snwprintf(wait, ARRAYSIZE(wait), seconds < 120 ? L"Starts after 1 minute. Change this in Windows" :
			L"Starts after %u minutes. Change this in Windows", (seconds + 30) / 60);
		control_of(IDC_WAIT_TIME)->more = wait;
		repaint(IDC_WAIT_TIME);
	}
	if (install_is_screensaver_file()) {
		describe_one(IDC_STARTUP, L"Open Skifte to change this");
		describe_one(IDC_SAVER, L"Open Skifte to change this");
		describe_one(IDC_REMOVE, L"Open Skifte to do this");
	}
}

/* Looks what the monitors show. */
static void look_at_desk(void) {
	const int before = dialog.desk.count;
	if (!dialog.com || !desktop_look(&dialog.desk)) {
		const SIZE screen = screen_size();
		dialog.desk = (Desk){.count = 1, .list = {{.at = {0, 0, screen.cx, screen.cy}}}};
	}
	/* Whether what's created for is still to be had. */
	const bool across = dialog.loaded.span && dialog.desk.can_span,
		gone = dialog.target == TARGET_ALL ? !dialog.desk.can_span : across && dialog.target != TARGET_PHONE;
	if (dialog.desk.count == before && !gone) return;
	/* The main one is where places are counted from. */
	dialog.desk_at = 0;
	for (int i = 0; i < dialog.desk.count; i++)
		if (!dialog.desk.list[i].at.left && !dialog.desk.list[i].at.top) dialog.desk_at = i;
	if (dialog.target != TARGET_PHONE) dialog.target = across ? TARGET_ALL : dialog.desk_at;
}

/* What the first wallpaper will be. */
static void pick_first(void) {
	const SIZE size = desk_size();
	Recent recent = {0};
	recent_add(&recent, dialog.first);
	Pattern p = settings_pick_good(&dialog.settings, store_new_seed(), recent.seeds, recent.count, size.cx, size.cy, &dialog.first);
	dialog.first = seed_exact(dialog.first, p.set);
}

static void start(void) {
	dialog.first_run = !store_exists() && !install_is_screensaver_file();
	dialog.settings = store_load();
	memcpy(&dialog.loaded, &dialog.settings, sizeof dialog.loaded);
	dialog.minutes_before = dialog.settings.wallpaper_minutes;
	dialog.lock_before = dialog.settings.lock_screen;
	dialog.startup = dialog.startup_before = install_startup_get();
	dialog.saver = dialog.saver_before = install_saver_get();
	dialog.saver_old = dialog.saver && !install_is_screensaver_file() && install_saver_is_old();
	if (dialog.first_run && !install_is_temporary()) dialog.startup = true; /* it's in sight, to be turned off */
	if (dialog.first_run) dialog.settings.lock_screen = settings_default().lock_screen;
	while (dialog.own < OWN_COUNT - 1 && dialog.settings.own && !(dialog.settings.own >> dialog.own & 1)) dialog.own++;
	dialog.make_kind = dialog.make_set = -1;
	dialog.seed = store_new_seed();
	dialog.com = com_start();
	look_at_desk();
	if (dialog.first_run) pick_first();
	dialog.kinds_seen = store_kinds_seen();
	HINSTANCE instance = dialog.instance;
	SendMessageW(dialog.window, WM_SETICON, ICON_BIG, (LPARAM)LoadIconW(instance, MAKEINTRESOURCEW(IDI_APP)));
	SendMessageW(dialog.window, WM_SETICON, ICON_SMALL,
		(LPARAM)LoadImageW(instance, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON,
			GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
	/* Or Windows would size the controls as well. It's new in Windows 10 1703. */
	BOOL(WINAPI *leave)(HWND, int, int) =
		(void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetDialogDpiChangeBehavior");
	if (leave) leave(dialog.window, DDC_DISABLE_ALL, DDC_DISABLE_ALL);
	ui_dark_menus();
	add_all();
	place_window((int)GetDpiForWindow(dialog.window), NULL);
	start_artist();
	if (install_is_screensaver_file()) {
		/* Opened from Windows' dialog, this is the screensaver's copy: it can't start the tray
		 * at sign-in, and can't delete or replace itself. */
		enable(IDC_STARTUP, false);
		enable(IDC_SAVER, false);
		enable(IDC_REMOVE, false);
	}
	fill();
	want_pictures(true);
	show_page(P_PATTERNS);
	fill_gallery();
	describe();
	enable(IDC_BACK, false);
	SetFocus(control_of(IDC_PAGES)->window);
}

/* --- Saving --- */

static void say(HWND owner, const wchar_t *text, UINT icon) {
	MessageBoxW(owner, text, APP_TITLE, MB_OK | icon);
}

static void say_if_left(HWND owner) {
	wchar_t path[PATH_ROOM], text[PATH_ROOM + 128];
	if (!install_saver_path(path, PATH_ROOM) || GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
		return;
	_snwprintf(text, ARRAYSIZE(text), L"The screensaver is off, but its file couldn't be deleted without "
		L"approval:\n\n%ls\n\nYou can delete it yourself.", path);
	say(owner, text, MB_ICONINFORMATION);
}

/* Saves what's chosen. False, with the window left open, if something couldn't be done. */
static bool save(void) {
	HWND window = dialog.window;
	bool startup = dialog.startup, saver = dialog.saver;
	/* Only what was changed here: the rest may have been changed elsewhere while this was open. */
	bool new_startup = startup != dialog.startup_before && startup != install_startup_get();
	bool new_saver = saver != dialog.saver_before && saver != install_saver_get();
	if (startup && new_startup && install_is_temporary()) {
		say(window, L"Skifte can't start when you sign in because it's running from a temporary folder or a "
			L"zip file.\n\nQuit Skifte, move Skifte.exe to a permanent folder and start it again.", MB_ICONINFORMATION);
		dialog.startup = false;
		tick(IDC_STARTUP, false);
		return false;
	}
	/* The screensaver first, as the user may not approve, and then nothing should be changed. */
	if (new_saver) {
		if (!install_saver_set(saver)) {
			say(window, L"The screensaver wasn't changed. This needs administrator approval.", MB_ICONWARNING);
			return false;
		}
		if (!saver) say_if_left(window);
	} else if (!dialog.asked_to_update && install_saver_get() && install_saver_is_old()) {
		dialog.asked_to_update = true;
		if (MessageBoxW(window, L"Your screensaver is from an older version of Skifte. Update it? Windows will ask for "
				L"approval.", APP_TITLE, MB_OKCANCEL | MB_ICONINFORMATION) == IDOK)
			install_saver_set(true); /* if it isn't approved, the older version goes on working */
	}
	dialog.saver_before = saver;
	if (new_startup && !install_startup_set(startup)) {
		say(window, L"Windows blocked the change to startup apps.", MB_ICONWARNING);
		return false;
	}
	dialog.startup_before = startup;
	/* The tray's menu changes these two. */
	Settings now = store_load(), *s = &dialog.settings;
	s->paused = now.paused && s->wallpaper_minutes == dialog.minutes_before; /* another time was asked for */
	if (!dialog.first_run && s->wallpaper_minutes == dialog.minutes_before) s->wallpaper_minutes = now.wallpaper_minutes;
	if (!store_save(s)) {
		say(window, L"The settings couldn't be saved.", MB_ICONWARNING);
		return false;
	}
	/* At the first start it comes with the first wallpaper. */
	if (s->lock_screen != dialog.lock_before && !dialog.first_run) {
		HANDLE process = start_self(L"--lock");
		if (process) CloseHandle(process);
	}
	dialog.lock_before = s->lock_screen;
	dialog.minutes_before = s->wallpaper_minutes;
	name_choice(IDC_MINUTES);
	memcpy(&dialog.loaded, s, sizeof dialog.loaded);
	describe();
	return true;
}

static void tell_tray(UINT message, WPARAM w, LPARAM l) {
	HWND tray = FindWindowW(TRAY_CLASS, NULL);
	if (tray) PostMessageW(tray, message, w, l);
}

void tell_lock_screen(HWND owner, enum Restore restored) {
	if (restored == RESTORED) return;
	say(owner, restored == RESTORE_FAILED ?
		L"Your previous lock screen picture couldn't be restored. It's saved in "
		L"%LOCALAPPDATA%\\Skifte. You can set it in Windows' lock screen settings." :
		L"Your previous lock screen picture is back, but apps can't turn Windows Spotlight on. "
		L"You can do that in Windows' lock screen settings.", MB_ICONINFORMATION);
	ShellExecuteW(NULL, L"open", L"ms-settings:lockscreen", NULL, NULL, SW_SHOWNORMAL);
}

/* True if it's all gone. */
static bool take_away(HWND owner) {
	if (MessageBoxW(owner,
			L"Remove Skifte? This restores your previous wallpaper, lock screen and screensaver, and deletes "
			L"your Skifte settings and favourites.",
			APP_TITLE, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
		return false;
	enum Restore lock_screen = RESTORED;
	bool ran = FindWindowW(TRAY_CLASS, NULL) != NULL;
	enum Restore restored = com_start() ? install_remove(&lock_screen) : RESTORE_FAILED;
	if (restored == RESTORE_FAILED) {
		say(owner, L"Your previous wallpaper couldn't be restored, so your Skifte settings were kept. "
			L"Choose a wallpaper in Windows' background settings and try again.", MB_ICONWARNING);
		HANDLE tray = ran ? start_self(L"") : NULL; /* it was ended first */
		if (tray) CloseHandle(tray);
		return false;
	}
	say_if_left(owner);
	tell_lock_screen(owner, lock_screen);
	if (restored == RESTORED_NOT_SPOTLIGHT) {
		say(owner, L"Apps can't turn Windows Spotlight on. You can do that in Windows' "
			L"background settings.", MB_ICONINFORMATION);
		ShellExecuteW(NULL, L"open", L"ms-settings:personalization-background", NULL, NULL,
			SW_SHOWNORMAL);
	}
	say(owner, L"Skifte has been removed. You can now delete Skifte.exe.", MB_ICONINFORMATION);
	return true;
}

/* Windows' own dialog for how long to wait before the screensaver. Found by its full path: by
 * name alone, one lying beside this program would be run. */
static void open_wait_time(HWND owner) {
	wchar_t folder[MAX_PATH], path[MAX_PATH + 16];
	UINT length = GetSystemDirectoryW(folder, MAX_PATH);
	if (length == 0 || length >= MAX_PATH) return;
	_snwprintf(path, ARRAYSIZE(path), L"%ls\\control.exe", folder);
	ShellExecuteW(owner, L"open", path, L"desk.cpl,,@screensaver", folder, SW_SHOWNORMAL);
}

/* Saves, and has the tray go by it. The window stays open. */
static bool apply(void) {
	bool first = dialog.first_run;
	/* The first wallpaper is the one that was shown. */
	if (first) store_set_wanted(dialog.first);
	if (!save()) {
		show_choice();
		return false;
	}
	dialog.saver_old = false;
	if (first) {
		/* The tray waits for this. */
		dialog.first_run = false;
		dialog.started = true;
		HANDLE saved = OpenEventW(EVENT_MODIFY_STATE, FALSE, SETTINGS_SAVED);
		if (saved) {
			SetEvent(saved);
			CloseHandle(saved);
		}
		Control *close = control_of(IDCANCEL);
		close->text = L"Close";
		SetWindowTextW(close->window, close->text);
		repaint(IDCANCEL);
	} else tell_tray(TRAY_RELOAD, 0, 0);
	look_at_desk();
	show_choice();
	return true;
}

/* The monitor to ask the tray for, by its key as a number, or 0 for all. */
static uint64_t key_number(int at) {
	return dialog.desk.count > 1 && !dialog.loaded.one_for_all ? _wcstoui64(dialog.desk.list[at].screen.key, NULL, 16) : 0;
}

/* Puts what was created on the desktop. The settings are saved first only if it wouldn't look the same without. */
static void use_preview(void) {
	const Settings *s = &dialog.settings, *saved = &dialog.loaded;
	const bool first = dialog.first_run, alike = !first && !memcmp(&s->look, &saved->look, sizeof s->look) &&
		!memcmp(s->own_colors, saved->own_colors, sizeof s->own_colors);
	if (!alike && why_not()) {
		say(dialog.window, why_not(), MB_ICONINFORMATION);
		return;
	}
	if (!tray_runs()) {
		say(dialog.window, L"Skifte isn't running. Start it and try again.",
			MB_ICONINFORMATION);
		return;
	}
	if (first) dialog.first = dialog.seed;
	if ((!alike && !apply()) || first) return;
	uint64_t to = dialog.target == TARGET_ALL ? NEXT_ACROSS : key_number(dialog.target == TARGET_PHONE ? dialog.desk_at : dialog.target);
	tell_tray(TRAY_NEXT, to ? to : NEXT_SEED, (LPARAM)dialog.seed);
}

/* The next one for the monitor at the top left, or the one before. */
static void change_desk(enum Render what) {
	if (dialog.first_run) {
		pick_first();
		show_choice();
	} else tell_tray(TRAY_ASK, what, desks_differ() ? (LPARAM)key_number(dialog.desk_at) : 0);
}

/* --- What the user does --- */

static void choose_from_list(int id) {
	List list = list_of(id);
	ui_dark_menus();
	HMENU menu = CreatePopupMenu();
	for (int i = 0; i < list.count; i++) {
		AppendMenuW(menu, MF_STRING, (UINT_PTR)(i + 1), list.texts[i]);
		if (list.values[i] == *list.chosen) CheckMenuRadioItem(menu, 0, (UINT)i, (UINT)i, MF_BYPOSITION);
	}
	RECT at;
	GetWindowRect(control_of(id)->window, &at);
	int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_NONOTIFY, at.right - px(8),
		at.bottom - px(8), 0, dialog.window, NULL);
	DestroyMenu(menu);
	if (chosen > 0) *list.chosen = list.values[chosen - 1];
	name_choice(id);
}

/* Every half hour of the day, in columns. */
static void choose_time(int id) {
	enum { STEP = 30, COLUMNS = 4 };
	int *time = time_of(id), count = 24 * 60 / STEP;
	ui_dark_menus();
	HMENU menu = CreatePopupMenu();
	for (int i = 0; i < count; i++) {
		wchar_t text[16];
		time_text(i * STEP, text);
		AppendMenuW(menu, MF_STRING | (i && i % (count / COLUMNS) == 0 ? MF_MENUBREAK : 0), (UINT_PTR)(i + 1), text);
		if (i * STEP == *time) CheckMenuRadioItem(menu, 0, (UINT)i, (UINT)i, MF_BYPOSITION);
	}
	RECT at;
	GetWindowRect(control_of(id)->window, &at);
	int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_NONOTIFY, at.right, at.bottom - px(8), 0,
		dialog.window, NULL);
	DestroyMenu(menu);
	if (chosen <= 0) return;
	*time = (chosen - 1) * STEP;
	name_time(id);
	want_pictures(false);
}

/* Before the preview shows another. */
static void remember(void) {
	int most = ARRAYSIZE(dialog.past);
	recent_add(&dialog.recent, dialog.seed);
	if (dialog.past_count == most) memmove(dialog.past, &dialog.past[1], (size_t)--dialog.past_count * sizeof *dialog.past);
	dialog.past[dialog.past_count++] = dialog.seed;
	enable(IDC_BACK, true);
}

static void go_back(void) {
	if (!dialog.past_count) return;
	dialog.seed = dialog.past[--dialog.past_count];
	enable(IDC_BACK, dialog.past_count > 0);
	repaint(IDC_BACK);
	show_choice();
}

/* The colours to change are those that were clicked last. */
static void show_own(int set) {
	if (own_of_set(set) < 0 || own_of_set(set) == dialog.own) return;
	dialog.own = own_of_set(set);
	for (int i = 0; i < 4; i++) repaint(IDC_OWN + i);
	InvalidateRect(dialog.scroller, NULL, FALSE);
}

static void see_kind(int kind) {
	if (dialog.kinds_seen >> kind & 1) return;
	dialog.kinds_seen |= (uint64_t)1 << kind;
	store_set_kinds_seen(dialog.kinds_seen);
	repaint_tile(IDC_TRY_KINDS + kind);
}

/* Creates another of what's asked for. */
static void make(void) {
	const SIZE size = target_size();
	if (dialog.made) remember();
	dialog.made = true;
	Pattern p = settings_make(&dialog.settings, dialog.make_kind, dialog.make_set, store_new_seed(), &dialog.recent, size.cx, size.cy,
		&dialog.seed);
	see_kind((int)p.kind);
	show_choice();
}

/* After the user's own colours were changed: they're used from now on. */
static void own_changed(void) {
	int set = set_of_own(dialog.own);
	settings_use(&dialog.settings, set, true);
	tick(IDC_SETS + set, true);
	repaint_tile(IDC_SETS + set);
	for (int i = 0; i < 4; i++) repaint(IDC_OWN + i);
	draw_gallery_again();
	show_choice();
}

/* A function of Windows' library of dialogs. */
static void *windows_dialog(const char *name) {
	HMODULE library = LoadLibraryExW(L"comdlg32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	return library ? (void *)GetProcAddress(library, name) : NULL;
}

static void choose_color(int number) {
	static COLORREF custom[16];
	uint32_t *color = &dialog.settings.own_colors[dialog.own][number];
	for (int i = 0; i < 16; i++) custom[i] = of_number(dialog.settings.own_colors[i / 4 % OWN_COUNT][i % 4]);
	CHOOSECOLORW choose = {.lStructSize = sizeof choose, .hwndOwner = dialog.window,
		.rgbResult = of_number(*color), .lpCustColors = custom, .Flags = CC_RGBINIT | CC_FULLOPEN};
	BOOL(WINAPI *ask)(CHOOSECOLORW *) = windows_dialog("ChooseColorW");
	if (!ask || !ask(&choose)) return;
	COLORREF c = choose.rgbResult;
	*color = (uint32_t)GetRValue(c) << 16 | (uint32_t)GetGValue(c) << 8 | GetBValue(c);
	own_changed();
}

static void choose_colors_from_picture(void) {
	enum { SIDE = 128 }; /* enough to tell its colours by */
	static uint8_t pixels[SIDE * SIDE * 4];
	wchar_t path[PATH_ROOM] = L"";
	OPENFILENAMEW choose = {.lStructSize = sizeof choose, .hwndOwner = dialog.window, .lpstrFile = path, .nMaxFile = PATH_ROOM,
		.lpstrFilter = L"Pictures\0*.jpg;*.jpeg;*.png;*.bmp;*.gif;*.webp;*.heic;*.avif;*.tif;*.tiff;*.jxr\0All files\0*.*\0",
		.lpstrTitle = L"Get colours from a picture", .Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_EXPLORER};
	bool com = com_start();
	BOOL(WINAPI *ask)(OPENFILENAMEW *) = windows_dialog("GetOpenFileNameW");
	if (!ask || !ask(&choose)) return;
	if (!com || !picture_read(path, pixels, SIDE, SIDE)) {
		say(dialog.window, L"This picture can't be opened.", MB_ICONINFORMATION);
		return;
	}
	swatch_of(pixels, SIDE * SIDE, dialog.settings.own_colors[dialog.own]);
	own_changed();
}

static void set_bit(uint64_t *bits, int number, bool on) {
	*bits = on ? *bits | (uint64_t)1 << number : *bits & ~((uint64_t)1 << number);
}

/* True if it was a choice among the patterns and colours, or one of the switches. */
static bool ticked(int id, bool on) {
	Settings *s = &dialog.settings;
	if (id >= IDC_KINDS && id < IDC_KINDS + KIND_COUNT) set_bit(&s->kinds, id - IDC_KINDS, on);
	else if (id >= IDC_SETS && id < IDC_SETS + SET_NUMBERS) {
		settings_use(s, id - IDC_SETS, on);
		show_own(id - IDC_SETS);
	}
	else if (id == IDC_USE_KIND) tick(IDC_KINDS + dialog.shown.kind, on), set_bit(&s->kinds, dialog.shown.kind, on);
	else if (id == IDC_USE_SET) tick(IDC_SETS + dialog.shown.set, on), settings_use(s, dialog.shown.set, on);
	else {
		if (id == IDC_NIGHT) {
			s->night_dims = on;
			enable(IDC_NIGHT_FROM, on);
			enable(IDC_NIGHT_TO, on);
			want_pictures(false);
		}
		else if (id == IDC_DESKTOPS) s->all_desktops = on;
		else if (id == IDC_SAVER_SPAN) s->saver_span = on;
		else if (id == IDC_ITS_OWN) {
			s->its_own = on;
			show_choice();
		}
		else if (id == IDC_UPDATES) s->updates = on;
		else if (id == IDC_STARTUP || id == IDC_STARTUP_FIRST) {
			dialog.startup = on;
			tick_startup(on);
		}
		else if (id == IDC_SAVER) dialog.saver = on;
		else return false;
		return true;
	}
	repaint_tile(id == IDC_USE_KIND ? IDC_KINDS + (int)dialog.shown.kind : id == IDC_USE_SET ? IDC_SETS + dialog.shown.set : id);
	show_choice();
	return true;
}

static void command(int id);
static void close_window(void);

/* Windows gives the second click only as this. */
static void double_clicked(int id) {
	if ((id >= IDC_KINDS && id < IDC_KINDS + KIND_COUNT) || (id >= IDC_SETS && id < IDC_SETS + SET_NUMBERS)) {
		bool on = IsDlgButtonChecked(GetParent(control_of(id)->window), id) != BST_CHECKED;
		tick(id, on);
		ticked(id, on);
	} else if (id >= IDC_TRY_KINDS && id < IDC_TRY_SETS + SET_NUMBERS) command(id);
}

static void do_command(int id, int code) {
	if (code == BN_CLICKED) command(id);
	else if (code == BN_DOUBLECLICKED) double_clicked(id);
	else if (code == BN_SETFOCUS) {
		/* Not when it's only back from another window: the page may have been scrolled since. */
		bool back = dialog.left && GetFocus() == dialog.left;
		dialog.left = NULL;
		if (!back) show_control(id);
	}
}

static void on_command(int id, int code) {
	do_command(id, code);
	if (code != BN_SETFOCUS) allow_save();
}

/* Select all or Clear, for a group of tiles. */
static void choose_group(int group, bool on) {
	Settings *s = &dialog.settings;
	if (group < GROUP_SETS) {
		uint64_t kinds = kinds_of_style((enum Style)group);
		s->kinds = on ? s->kinds | kinds : s->kinds & ~kinds;
	} else if (group == GROUP_SETS) s->sets = on ? (1u << SET_COUNT) - 1 : 0;
	else {
		s->made_up = s->accent = on;
		s->own = on ? ALL_OWN : 0;
	}
	fill();
}

/* What the gallery shows: what's been on the desktop lately, and the favourites. */
static void fill_gallery(void) {
	uint64_t seeds[LATELY_MOST], favourites[FAVOURITES_MOST], before[GALLERY_COUNT], now[GALLERY_COUNT] = {0};
	int count = store_lately(seeds), favourite_count = store_favourites(favourites);
	Settings saved = store_load();
	for (int i = 0; i < RECENT_SHOWN && i < count; i++) {
		/* As it is by what was saved: what's being chosen here must not make another of it. */
		uint64_t used;
		Pattern p = store_pick(&saved, seeds[i], &used);
		now[i] = seed_is_link(used) ? used : seed_exact(used, p.set);
	}
	for (int i = 0; i < favourite_count; i++) now[RECENT_SHOWN + i] = favourites[i];
	memcpy(before, dialog.gallery, sizeof before);
	if (memcmp(before, now, sizeof before) == 0) return;
	memcpy(dialog.gallery, now, sizeof now);
	/* The pictures go along with their seeds, and only those that are new are drawn. */
	uint32_t *pictures[GALLERY_COUNT];
	SIZE sizes[GALLERY_COUNT];
	bool stale[GALLERY_COUNT];
	memcpy(pictures, &dialog.pictures[GALLERY], sizeof pictures);
	memcpy(sizes, &dialog.sizes[GALLERY], sizeof sizes);
	memcpy(stale, dialog.gallery_stale, sizeof stale);
	for (int i = 0; i < GALLERY_COUNT; i++) {
		dialog.pictures[GALLERY + i] = NULL;
		dialog.gallery_stale[i] = now[i] != 0;
		for (int k = 0; k < GALLERY_COUNT && now[i] && !dialog.pictures[GALLERY + i]; k++) {
			if (before[k] != now[i] || !pictures[k]) continue;
			dialog.pictures[GALLERY + i] = pictures[k];
			dialog.sizes[GALLERY + i] = sizes[k];
			dialog.gallery_stale[i] = stale[k];
			pictures[k] = NULL;
		}
	}
	for (int k = 0; k < GALLERY_COUNT; k++) free(pictures[k]);
	dialog.gallery_turn++;
	shift_gallery(count > PICKS ? PICK_H + 8 : 0);
	make_favourites(favourite_count);
	describe();
	name_hearts();
	show_page(dialog.page);
	for (int i = 0; i < GALLERY_COUNT; i++) repaint(IDC_RECENT + i); /* other pictures in the same places */
}

/* After a change that all of its pictures show. */
static void draw_gallery_again(void) {
	for (int i = 0; i < GALLERY_COUNT; i++) dialog.gallery_stale[i] = dialog.gallery[i] != 0;
	dialog.gallery_turn++; /* any on their way are as they were */
	want_more_gallery();
}

/* Opens one on the page to create with, which then goes on with more like it. */
static void open_in_create(uint64_t seed) {
	uint64_t used;
	if (dialog.made) remember();
	dialog.shown = store_pick(&dialog.settings, seed, &used);
	dialog.seed = seed_is_link(used) ? used : seed_exact(used, dialog.shown.set);
	dialog.made = true;
	dialog.make_kind = (int)dialog.shown.kind;
	const int set = dialog.shown.set;
	dialog.make_set = set_is_offered(set) || (set == SET_ITS_OWN && kind_has_own(dialog.make_kind)) ? set : -1;
	show_page(P_CREATE);
	want_pictures(false);
	show_choice();
}

static void set_favourite(uint64_t seed, bool on) {
	Settings own = dialog.settings;
	if (seed == dialog.desk_seed && seed != dialog.seed) memcpy(own.accent_colors, dialog.desk.list[dialog.desk_at].accent, sizeof own.accent_colors);
	if (store_change_favourites(&seed, 1, on, &own) == FAVOURITES_NO_ROOM) {
		say(dialog.window, FAVOURITES_FULL, MB_ICONINFORMATION);
		return;
	}
	fill_gallery();
	name_hearts();
}

enum { MENU_PREVIEW = 1, MENU_USE, MENU_LIKE, MENU_SAVE_IT, MENU_COPY_IT, MENU_LINK_IT };

/* Of a picture in the gallery, of what's on the desktop, or of what was created. */
static HMENU picture_menu(int id, bool favourite) {
	HMENU menu = CreatePopupMenu();
	if (id != IDC_MAKE_KIND) AppendMenuW(menu, MF_STRING, MENU_PREVIEW, L"Open in Create");
	if (id != IDC_DESK) AppendMenuW(menu, MF_STRING | (tray_runs() ? 0 : MF_GRAYED), MENU_USE, L"Set as wallpaper");
	AppendMenuW(menu, MF_STRING, MENU_LIKE, favourite ? L"Remove from favourites" : L"Add to favourites");
	AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
	AppendMenuW(menu, MF_STRING, MENU_SAVE_IT, L"Save picture");
	AppendMenuW(menu, MF_STRING, MENU_COPY_IT, L"Copy picture");
	AppendMenuW(menu, MF_STRING, MENU_LINK_IT, L"Copy link");
	return menu;
}

/* By a process of its own, as from the tray's menu: a large picture takes a while. It's drawn as it's
 * shown here, with what isn't saved yet. */
static void start_with(const wchar_t *word, uint64_t seed, const Settings *settings, SIZE screen) {
	wchar_t words[96];
	DWORD shared_by = store_share(settings) ? GetCurrentProcessId() : 0;
	_snwprintf(words, ARRAYSIZE(words), L"%ls %I64u %lu %ld %ld", word, (unsigned long long)seed, (unsigned long)shared_by,
		screen.cx, screen.cy);
	HANDLE process = start_self(words);
	if (process) CloseHandle(process);
}

/* What was created, in the shape of the screen it's for. */
static void save_created(const wchar_t *word) {
	Settings s = dialog.settings;
	s.save_shape = dialog.target == TARGET_PHONE ? SAVE_PHONE : SAVE_AS_MONITOR;
	start_with(word, dialog.seed, &s, target_size());
}

/* A pattern or colours from their tile. */
static void show_tile_menu(HWND window, int id) {
	RECT at;
	GetWindowRect(window, &at);
	ui_dark_menus();
	HMENU menu = CreatePopupMenu();
	AppendMenuW(menu, MF_STRING, MENU_PREVIEW, L"Open in Create");
	const bool chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, at.left + px(8), at.bottom - px(8), 0, dialog.window, NULL);
	DestroyMenu(menu);
	if (!chosen) return;
	if (is_kind(id)) dialog.make_kind = number_of(id);
	else dialog.make_set = number_of(id);
	if (dialog.make_set == SET_ITS_OWN && dialog.make_kind >= 0 && !kind_has_own(dialog.make_kind)) dialog.make_set = -1;
	const bool made = dialog.made;
	show_page(P_CREATE); /* which makes the first */
	if (made) make();
}

/* For a click on a picture, or the keyboard anywhere. */
static void show_menu(HWND window, LPARAM place) {
	int id = GetDlgCtrlID(window);
	if (window != dialog.window && (is_kind(id) || is_set(id))) {
		show_tile_menu(window, id);
		return;
	}
	const int number = id - IDC_RECENT;
	const bool in_gallery = number >= 0 && number < GALLERY_COUNT;
	if (in_gallery && !dialog.gallery[number]) return;
	POINT at = {(short)LOWORD(place), (short)HIWORD(place)};
	RECT desk = {px(16), px(16), px(16 + DESK_W), px(16 + DESK_H)};
	RECT created = {px(LEFT), px(PREVIEW_Y), px(LEFT + PREVIEW_W), px(PREVIEW_Y + PREVIEW_H)}, shown;
	MapWindowPoints(dialog.window, NULL, (POINT *)&desk, 2);
	MapWindowPoints(dialog.window, NULL, (POINT *)&created, 2);
	if (in_gallery) GetWindowRect(window, &shown);
	else {
		const bool creating = dialog.page == P_CREATE && dialog.made && (place == -1 || PtInRect(&created, at));
		if (!creating && (!dialog.desk_known || (place != -1 && !PtInRect(&desk, at)))) return;
		id = creating ? IDC_MAKE_KIND : IDC_DESK;
		shown = creating ? created : desk;
	}
	const uint64_t seed = in_gallery ? dialog.gallery[number] : id == IDC_DESK ? dialog.desk_seed : dialog.seed;
	const bool favourite = (in_gallery && number >= RECENT_SHOWN) || is_favourite(seed);
	if (place == -1 || in_gallery) at = (POINT){shown.left + px(8), shown.bottom - px(8)};
	ui_dark_menus();
	HMENU menu = picture_menu(id, favourite);
	int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, at.x, at.y, 0, dialog.window, NULL);
	DestroyMenu(menu);
	const wchar_t *word = chosen == MENU_SAVE_IT ? L"--save" : chosen == MENU_COPY_IT ? L"--copy" : L"--link";
	switch (chosen) {
	case MENU_SAVE_IT:
	case MENU_COPY_IT:
	case MENU_LINK_IT:
		if (id == IDC_MAKE_KIND) save_created(word);
		else start_with(word, seed, &dialog.settings, id == IDC_DESK ? desk_size() : screen_size());
		break;
	case MENU_PREVIEW: open_in_create(seed); break;
	case MENU_USE:
		if (in_gallery) open_in_create(seed);
		use_preview();
		allow_save();
		break;
	case MENU_LIKE: set_favourite(seed, !favourite); break;
	}
}

/* A line of a list with pictures: painted here, as Windows' own menus with pictures are never dark. */
typedef struct {
	DWORD signature, length; /* these and the text are what screen readers look for */
	wchar_t *words;
	wchar_t text[64];
	int id, value; /* -2 for a heading */
} Choice;
#define HEADING (-2)
#define CHOICES_MOST (KIND_COUNT + STYLE_COUNT + 1)
_Static_assert(SET_NUMBERS + 4 <= CHOICES_MOST, "the colours fit too");

static struct {
	HMENU menu;
	int count, rows, in_column;
	Choice list[CHOICES_MOST];
} choices;

static void add_choice(int id, int value, const wchar_t *heading) {
	Choice *one = &choices.list[choices.count++];
	*one = (Choice){.signature = 0xaa0df00d, .words = one->text, .id = id, .value = value};
	if (heading) lstrcpynW(one->text, heading, ARRAYSIZE(one->text));
	else drop_text(id, value, one->text);
	one->length = (DWORD)wcslen(one->text);
	/* In columns, with no heading at the end of one. */
	const bool full = choices.in_column >= choices.rows - (heading != NULL);
	if (full) choices.in_column = 0;
	choices.in_column++;
	AppendMenuW(choices.menu, MF_OWNERDRAW | (full ? MF_MENUBREAK : 0) | (heading ? MF_SEPARATOR : 0), (UINT_PTR)(value + 2), (const wchar_t *)one);
}

static void measure_choice(MEASUREITEMSTRUCT *item) {
	item->itemWidth = (UINT)px(168);
	item->itemHeight = (UINT)(mini_size().cy + px(8));
}

static void draw_choice(const DRAWITEMSTRUCT *item) {
	const Choice *one = (const Choice *)item->itemData;
	const Palette *p = &dialog.colors;
	const RECT at = item->rcItem;
	const SIZE mini = mini_size();
	const bool chosen = one->value != HEADING && one->value == *drop_of(one->id), hot = item->itemState & ODS_SELECTED && one->value != HEADING;
	Canvas c;
	if (!canvas_make(&c, at.right - at.left, at.bottom - at.top)) return;
	canvas_fill(&c, p->card);
	if (hot) canvas_round(&c, px(2), px(1), c.w - px(4), c.h - px(2), px(5), p->border);
	if (chosen) canvas_round(&c, px(2), c.h / 4.0, px(3), c.h / 2.0, px(3) / 2.0, p->accent);
	RECT place = {px(10), (c.h - mini.cy) / 2, px(10) + mini.cx, (c.h + mini.cy) / 2};
	if (one->value == HEADING) place.right = 0;
	else if (!draw_mini(&c, one->id, one->value, place.left, place.top, px(4))) {
		canvas_round(&c, place.left, place.top, mini.cx, mini.cy, px(4), p->card_down);
		if (one->value < 0 || one->id == IDC_MAKE_SET) icon(&c, one->value < 0 ? 0xe8b1 : 0xe790, place, dialog.icons, p->text);
	}
	canvas_text(&c, one->text, (RECT){place.right + px(10), 0, c.w - px(4), c.h}, chosen || one->value == HEADING ? dialog.strong : dialog.body,
		p->text, ONE_LINE);
	BitBlt(item->hDC, at.left, at.top, c.w, c.h, c.dc, 0, 0, SRCCOPY);
	canvas_free(&c);
}

/* The screens have no pictures, so theirs is a menu like any other. */
static void fill_screens(HMENU menu) {
	for (int i = 0; i <= TARGET_PHONE; i++) {
		wchar_t text[64];
		if (i < TARGET_ALL ? i >= dialog.desk.count || (dialog.loaded.span && dialog.desk.can_span) : i == TARGET_ALL && !dialog.desk.can_span)
			continue;
		drop_text(IDC_FOR, i, text);
		AppendMenuW(menu, MF_STRING, (UINT_PTR)(i + 2), text);
		if (i == dialog.target) CheckMenuRadioItem(menu, (UINT)(i + 2), (UINT)(i + 2), (UINT)(i + 2), MF_BYCOMMAND);
	}
}

static void fill_choices(HMENU menu, int id) {
	MONITORINFO monitor = {.cbSize = sizeof monitor};
	GetMonitorInfoW(MonitorFromWindow(dialog.window, MONITOR_DEFAULTTONEAREST), &monitor);
	int rows = (monitor.rcWork.bottom - monitor.rcWork.top) / (mini_size().cy + px(8)) - 1, most = id == IDC_MAKE_KIND ? 18 : 14;
	choices.menu = menu;
	choices.count = choices.in_column = 0;
	choices.rows = rows > most ? most : rows < 4 ? 4 : rows;
	SetMenuInfo(menu, &(MENUINFO){.cbSize = sizeof(MENUINFO), .fMask = MIM_BACKGROUND, .hbrBack = dialog.card_brush});
	add_choice(id, -1, NULL);
	/* In the order of their pages. */
	for (int style = 0; id == IDC_MAKE_KIND && style < STYLE_COUNT; style++) {
		add_choice(id, HEADING, GROUP_NAMES[style]);
		for (int i = 0; i < KIND_COUNT; i++)
			if (KINDS[KIND_ORDER[i]].style == (enum Style)style) add_choice(id, KIND_ORDER[i], NULL);
	}
	if (id != IDC_MAKE_SET) return;
	if (dialog.make_kind < 0 || kind_has_own(dialog.make_kind)) add_choice(id, SET_ITS_OWN, NULL);
	for (int i = 0; i < SET_ITS_OWN; i++) {
		if (i == 0 || i == SET_COUNT) add_choice(id, HEADING, GROUP_NAMES[i ? GROUP_YOURS : GROUP_SETS]);
		if (set_is_offered(i)) add_choice(id, i, NULL);
	}
}

static void choose_drop(int id) {
	ui_dark_menus();
	HMENU menu = CreatePopupMenu();
	if (id == IDC_FOR) fill_screens(menu);
	else fill_choices(menu, id);
	RECT at;
	GetWindowRect(control_of(id)->window, &at);
	int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, at.left, at.bottom, 0, dialog.window, NULL);
	DestroyMenu(menu);
	if (chosen <= 0) return; /* and a heading can't be */
	*drop_of(id) = chosen - 2;
	if (id == IDC_MAKE_KIND && dialog.make_set == SET_ITS_OWN && dialog.make_kind >= 0 && !kind_has_own(dialog.make_kind))
		dialog.make_set = -1;
	if (id != IDC_FOR) make();
	else {
		want_pictures(false);
		show_choice();
		invalidate(LEFT, 0, ACROSS, UNDER_Y);
	}
}

/* A short link's pattern is asked for over the network, which can take long, so not by the window. */
static uint64_t link_seed;
static DWORD WINAPI fetch_copied_link(void *window) {
	enum Copied copied = desktop_link_copied(&link_seed);
	PostMessageW(window, LINK_OPENED, (WPARAM)copied, 0);
	return 0;
}

static void open_copied_link(void) {
	if (dialog.opening_link) return;
	HANDLE thread = CreateThread(NULL, 0, fetch_copied_link, dialog.window, 0, NULL);
	if (!thread) return;
	CloseHandle(thread);
	dialog.opening_link = true;
	enable(IDC_OPEN_LINK, false);
}

static void link_opened(enum Copied copied) {
	uint64_t seed = link_seed;
	dialog.opening_link = false;
	enable(IDC_OPEN_LINK, true);
	if (copied == COPIED_LINK) open_in_create(seed);
	else if (copied == COPIED_GONE)
		say(dialog.window, L"This link has expired or doesn't exist.", MB_ICONINFORMATION);
	else if (copied == COPIED_NEWER)
		say(dialog.window, L"This pattern needs a newer version of Skifte.", MB_ICONINFORMATION);
	else if (copied == COPIED_OTHER)
		say(dialog.window, L"Skifte can't open this link. It's a grid of patterns or too large.",
			MB_ICONINFORMATION);
	else if (copied == COPIED_OFFLINE)
		say(dialog.window, L"Couldn't connect to linjal.app. Check your internet connection and try again.", MB_ICONINFORMATION);
	else say(dialog.window, L"There's no Linjal link on the clipboard. Copy one from linjal.app and try again.", MB_ICONINFORMATION);
}

static void command(int id) {
	Settings *s = &dialog.settings, usual = settings_default();
	const Control *control = control_of(id);
	if (control && ticked(id, IsDlgButtonChecked(GetParent(control->window), id) == BST_CHECKED)) return;
	if (id >= IDC_TRY_KINDS && id < IDC_TRY_SETS + SET_NUMBERS) {
		const int mark = (is_kind(id) ? IDC_KINDS : IDC_SETS) + number_of(id);
		const bool on = !tile_on(id);
		if (is_kind(id)) see_kind(number_of(id));
		tick(mark, on);
		ticked(mark, on);
		return;
	}
	if (id >= IDC_GROUP_ALL && id < IDC_GROUP_ALL + GROUP_COUNT) {
		choose_group(id - IDC_GROUP_ALL, true);
		return;
	}
	if (id >= IDC_GROUP_NONE && id < IDC_GROUP_NONE + GROUP_COUNT) {
		choose_group(id - IDC_GROUP_NONE, false);
		return;
	}
	if (id >= IDC_GROUP_ONLY && id < IDC_GROUP_ONLY + STYLE_COUNT) {
		s->kinds = kinds_of_style((enum Style)(id - IDC_GROUP_ONLY));
		fill();
		return;
	}
	if (id >= IDC_PAGES && id < IDC_PAGES + PAGE_COUNT) {
		show_page(id - IDC_PAGES);
		if (id - IDC_PAGES == P_GALLERY && memcmp(&dialog.gallery_look, &s->look, sizeof s->look)) draw_gallery_again();
		return;
	}
	if (id >= IDC_OWN && id < IDC_OWN + 4) {
		choose_color(id - IDC_OWN);
		return;
	}
	if (id >= IDC_RECENT && id < IDC_RECENT + GALLERY_COUNT) {
		if (dialog.gallery[id - IDC_RECENT]) open_in_create(dialog.gallery[id - IDC_RECENT]);
		return;
	}
	switch (id) {
	case IDOK: apply(); return;
	case IDC_USE: use_preview(); return;
	case IDCANCEL:
		/* Cancel says what it does; Close doesn't say that changes are lost. */
		if (dialog.first_run) EndDialog(dialog.window, IDCANCEL);
		else close_window();
		return;
	case IDC_REMOVE:
		if (take_away(dialog.window)) EndDialog(dialog.window, IDCANCEL);
		return;
	case IDC_OWN_PICTURE: choose_colors_from_picture(); return;
	case IDC_WAIT_TIME: open_wait_time(dialog.window); return;
	case IDC_TRY_SAVER: {
		HANDLE process = start_self(L"/s");
		if (process) CloseHandle(process);
		return;
	}
	case IDC_LINJAL:
		ShellExecuteW(dialog.window, L"open", L"https://github.com/leonlarsson/linjal", NULL, NULL, SW_SHOWNORMAL);
		return;
	case IDC_UPDATE: update_open_page(); return;
	case IDC_MINUTES:
		choose_from_list(id);
		describe();
		return;
	case IDC_NIGHT_FROM:
	case IDC_NIGHT_TO: choose_time(id); return;
	case IDC_HOTKEY:
		choose_from_list(id);
		describe();
		return;
	case IDC_SECONDS:
	case IDC_SHAPE:
	case IDC_BATTERY:
	case IDC_LOCK:
	case IDC_TONE:
	case IDC_FADE:
	case IDC_FAVOURITES: choose_from_list(id); return;
	case IDC_MONITORS:
		choose_from_list(id);
		s->one_for_all = dialog.monitors != EACH_OWN;
		s->span = dialog.monitors == ACROSS_ALL;
		return;
	case IDC_BACK: go_back(); return;
	case IDC_HEART: set_favourite(dialog.seed, !is_favourite(dialog.seed)); return;
	case IDC_DESK_HEART: set_favourite(dialog.desk_seed, !is_favourite(dialog.desk_seed)); return;
	case IDC_DESK_NEXT: change_desk(RENDER_FORWARD); return;
	case IDC_DESK_BACK: change_desk(RENDER_PREVIOUS); return;
	case IDC_DESK:
		dialog.desk_at = (dialog.desk_at + 1) % dialog.desk.count;
		want_pictures(false);
		show_choice();
		return;
	case IDC_FOR:
	case IDC_MAKE_KIND:
	case IDC_MAKE_SET: choose_drop(id); return;
	case IDC_SAVE_PICTURE: save_created(L"--save"); return;
	case IDC_GENERATE: make(); return;
	case IDC_OPEN_LINK: open_copied_link(); return;
	case IDC_USUAL: s->look = usual.look; break;
	default: return;
	}
	fill();
}

/* Asks first if something would be lost. */
static void close_window(void) {
	int answer = IDNO;
	if (dialog.first_run)
		answer = MessageBoxW(dialog.window, L"Start Skifte with these settings?",
			APP_TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
	else if (is_changed())
		answer = MessageBoxW(dialog.window, L"Save your changes?", APP_TITLE, MB_YESNOCANCEL | MB_ICONQUESTION);
	if (answer == IDNO) EndDialog(dialog.window, IDCANCEL);
	else if (answer == IDYES && why_not()) say(dialog.window, why_not(), MB_ICONINFORMATION);
	else if (answer == IDYES && apply()) EndDialog(dialog.window, IDOK);
}

static void slid(HWND slider) {
	Look *look = &dialog.settings.look;
	int value = (int)SendMessageW(slider, TBM_GETPOS, 0, 0);
	switch (GetDlgCtrlID(slider)) {
	case IDC_LOOK_SIZE: look->size = value; break;
	case IDC_BRIGHTNESS: look->brightness = value; break;
	case IDC_STRENGTH: look->strength = value; break;
	}
	invalidate(LEFT + ACROSS - 60, 72, 60, 200);
	show_choice();
}

/* The size comes with it: it's of when it was drawn, and may not be what's wanted by now. */
static void keep_picture(WPARAM what, uint32_t *pixels) {
	int number = what & 0xffff, turn = what >> 16 & 0xff;
	if (number >= GALLERY && turn != (dialog.gallery_turn & 0xff)) {
		free(pixels);
		return;
	}
	if (number >= GALLERY) dialog.gallery_stale[number - GALLERY] = false;
	free(dialog.pictures[number]);
	dialog.pictures[number] = pixels;
	dialog.sizes[number] = (SIZE){(LONG)(what >> 24 & 0xffff), (LONG)(what >> 40 & 0xffff)};
	if (number == PREVIEW) invalidate(LEFT, PREVIEW_Y, ACROSS, PREVIEW_H);
	else if (number == DESKTOP) repaint(IDC_DESK);
	else if (number >= GALLERY) repaint(IDC_RECENT + number - GALLERY);
	else repaint_tile(IDC_TRY_KINDS + number);
}

static LRESULT custom_draw(const NMCUSTOMDRAW *draw) {
	const Control *c = control_of((int)draw->hdr.idFrom);
	if (!c) return CDRF_DODEFAULT;
	if (c->type == T_SLIDER) {
		if (draw->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
		if (draw->dwDrawStage != CDDS_ITEMPREPAINT) return CDRF_DODEFAULT;
		if (draw->dwItemSpec != TBCD_TICS) draw_slider(draw);
		return CDRF_SKIPDEFAULT;
	}
	if (draw->dwDrawStage != CDDS_PREERASE && draw->dwDrawStage != CDDS_PREPAINT) return CDRF_DODEFAULT;
	State state = state_of(c);
	state.hot = draw->uItemState & CDIS_HOT;
	state.down = draw->uItemState & CDIS_SELECTED;
	draw_control(draw->hdc, c, state);
	return CDRF_SKIPDEFAULT;
}

static INT_PTR CALLBACK on_message(HWND window, UINT message, WPARAM w, LPARAM l) {
	switch (message) {
	case WM_INITDIALOG:
		dialog.window = window;
		dialog.instance = (HINSTANCE)l;
		start();
		return FALSE; /* the focus is set */
	case WM_PAINT: paint(); return TRUE;
	case WM_ERASEBKGND: SetWindowLongPtrW(window, DWLP_MSGRESULT, 1); return TRUE;
	case WM_CTLCOLORBTN: return (INT_PTR)dialog.page_brush;
	case WM_CTLCOLORSTATIC: return (INT_PTR)dialog.card_brush;
	case WM_NOTIFY:
		if (((NMHDR *)l)->code != NM_CUSTOMDRAW) return FALSE;
		SetWindowLongPtrW(window, DWLP_MSGRESULT, custom_draw((const NMCUSTOMDRAW *)l));
		return TRUE;
	case WM_CLOSE: close_window(); return TRUE;
	case WM_COMMAND: on_command(LOWORD(w), HIWORD(w)); return TRUE;
	case WM_MOUSEWHEEL: on_wheel(w); return TRUE;
	case WM_HSCROLL: slid((HWND)l); return TRUE;
	case WM_CONTEXTMENU: show_menu((HWND)w, l); return TRUE;
	case WM_MEASUREITEM: measure_choice((MEASUREITEMSTRUCT *)l); return TRUE;
	case WM_DRAWITEM: draw_choice((const DRAWITEMSTRUCT *)l); return TRUE;
	case PICTURE: keep_picture(w, (uint32_t *)l); return TRUE;
	case LINK_OPENED: link_opened((enum Copied)w); return TRUE;
	case GALLERY_STALE:
		look_at_desk();
		fill_gallery();
		show_choice();
		return TRUE;
	case WM_ACTIVATE:
		if (LOWORD(w) == WA_INACTIVE) dialog.left = GetFocus();
		return FALSE; /* Windows keeps the focus and gives it back */
	case WM_DISPLAYCHANGE:
		look_at_desk();
		place_window((int)GetDpiForWindow(window), NULL);
		want_pictures(true);
		return TRUE;
	case WM_DPICHANGED:
		place_window(LOWORD(w), (const RECT *)l);
		want_pictures(true);
		return TRUE;
	case WM_SETTINGCHANGE:
	case WM_SYSCOLORCHANGE:
		if (text_scale() != dialog.text_scale) {
			place_window((int)GetDpiForWindow(window), NULL);
			want_pictures(true);
		}
		if (message == WM_SYSCOLORCHANGE || (l && lstrcmpiW((const wchar_t *)l, L"ImmersiveColorSet") == 0)) {
			take_looks();
			ui_accent_shades(dialog.settings.accent_colors);
			dialog.settings.dark_now = dialog.loaded.dark_now = ui_is_dark();
			if (dialog.settings.accent) show_choice();
		}
		return TRUE;
	case WM_DESTROY: stop_artist(); return TRUE;
	}
	return FALSE;
}

void dialog_gallery_changed(void) {
	HWND open = FindWindowW(DIALOG_CLASS, NULL);
	if (open) PostMessageW(open, GALLERY_STALE, 0, 0);
}

int dialog_run(HINSTANCE instance, HWND owner) {
	HWND open = FindWindowW(DIALOG_CLASS, NULL);
	if (open) {
		if (IsIconic(open)) ShowWindow(open, SW_RESTORE);
		SetForegroundWindow(open);
		return EXIT_DONE;
	}
	/* The manifest asks for the version of the controls that looks like today's Windows; it
	 * takes effect once this is loaded. */
	HMODULE library = LoadLibraryExW(L"comctl32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	BOOL(WINAPI *prepare)(const INITCOMMONCONTROLSEX *) =
		library ? (void *)GetProcAddress(library, "InitCommonControlsEx") : NULL;
	if (prepare) prepare(&(INITCOMMONCONTROLSEX){sizeof(INITCOMMONCONTROLSEX), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES});
	/* A class of its own, so that it can be found while it's open. */
	WNDCLASSW kind = {.lpfnWndProc = DefDlgProcW, .cbWndExtra = DLGWINDOWEXTRA, .hInstance = instance,
		.hCursor = LoadCursorW(NULL, IDC_ARROW), .lpszClassName = DIALOG_CLASS};
	RegisterClassW(&kind);
	WNDCLASSW scroller = {.lpfnWndProc = on_scroller, .hInstance = instance, .hCursor = LoadCursorW(NULL, IDC_ARROW),
		.lpszClassName = SCROLL_CLASS};
	RegisterClassW(&scroller);
	INT_PTR done = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_SETTINGS), owner, on_message,
		(LPARAM)instance);
	return done > 0 ? EXIT_DONE : EXIT_FAILED;
}
