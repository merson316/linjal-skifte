/* The settings. Windows' own buttons, boxes and sliders, so that the keyboard and screen readers
 * work as everywhere, but painted here: Windows has no dark ones to give, nor any with pictures. */
#include "dialog.h"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <stdio.h>
#include <stdlib.h>

#include "com.h"
#include "desktop.h"
#include "core/raster.h"
#include "install.h"
#include "store.h"
#include "tray.h"
#include "ui.h"

#define PICTURE (WM_APP + 1) /* one is drawn: its number, and the pixels to keep or free */
#define PREVIEW KIND_COUNT   /* its number; the kinds' own come first */
#define RECENT_SHOWN 6
#define GALLERY (PREVIEW + 1) /* the first of the gallery's: the recent ones, then the favourites */
#define GALLERY_COUNT (RECENT_SHOWN + FAVOURITES_MOST)
#define PICTURE_COUNT (GALLERY + GALLERY_COUNT)

/* Sizes are in pixels at 96 to the inch. */
enum {
	WIDTH = 860, HEIGHT = 584, RAIL = 340,
	LEFT = RAIL + 24, ACROSS = WIDTH - LEFT - 24, /* of a page */
	PREVIEW_W = 308, PREVIEW_H = 173,
	TILE_W = 72, TILE_H = 72, TILE_PICTURE_H = 52, TILES = 6, /* across */
	SET_W = 88, SET_H = 60, SETS_ACROSS = 5,
	CARD_H = 60,
};

enum Page { P_PATTERNS, P_COLORS, P_SCHEDULE, P_SAVER, P_GALLERY, P_ADVANCED, PAGE_COUNT, P_ALWAYS = PAGE_COUNT };

static const struct {
	const wchar_t *name;
	wchar_t icon;
} PAGES[PAGE_COUNT] = {{L"Patterns", 0xe80a}, {L"Colours", 0xe790}, {L"Schedule", 0xe823},
	{L"Screensaver", 0xe7f4}, {L"Gallery", 0xe91b}, {L"Advanced", 0xe9e9}};

static const wchar_t *const SECONDS_TEXT[SECONDS_COUNT] = {L"10 seconds", L"30 seconds",
	L"1 minute", L"5 minutes"};
static const wchar_t *const FADES_TEXT[FADES_COUNT] = {L"None", L"1 second", L"3 seconds"};
static const int SHAPES[SAVE_SHAPES_COUNT] = {SAVE_AS_MONITOR, SAVE_WIDE};
static const wchar_t *const SHAPES_TEXT[SAVE_SHAPES_COUNT] = {L"Same as my monitor", L"16:9 (7680 x 4320)"};
enum { EACH_OWN, ALL_ALIKE, ACROSS_ALL, MONITORS_CHOICES };
static const int MONITORS_VALUES[MONITORS_CHOICES] = {EACH_OWN, ALL_ALIKE, ACROSS_ALL};
static const wchar_t *const MONITORS_TEXT[MONITORS_CHOICES] = {L"A pattern for each",
	L"The same on all", L"One across all"};
static const int FAVOURITES_VALUES[FAVOURITES_CHOICES] = {FAVOURITES_NEVER, FAVOURITES_SOMETIMES,
	FAVOURITES_OFTEN, FAVOURITES_ONLY};
static const wchar_t *const FAVOURITES_TEXT[FAVOURITES_CHOICES] = {L"Never", L"Now and then", L"Often",
	L"Only favourites"};

enum Type {
	T_PAGE,    /* a line of the list of pages */
	T_BUTTON,
	T_MAIN,    /* a button in the accent colour */
	T_LINK,    /* only words */
	T_KIND,    /* a pattern's picture to tick */
	T_SET,     /* colours to tick */
	T_OWN,     /* one of the user's colours */
	T_SWITCH,  /* a whole line with something to turn on */
	T_CHOICE,  /* a whole line with a list to choose from */
	T_ACTION,  /* a whole line that does something */
	T_SLIDER,
	T_PICK,    /* a picture in the gallery */
	T_HEART,   /* to make the preview a favourite */
};

typedef struct {
	int id;
	enum Type type;
	int page, x, y, w, h;
	const wchar_t *text, *more;
	HWND window;
} Control;

#define MOST_CONTROLS 140

static struct {
	HWND window;
	HINSTANCE instance;
	int dpi;
	Palette colors;
	HBRUSH page_brush, card_brush;
	HFONT body, strong, title, small, icons, small_icons;
	Control controls[MOST_CONTROLS];
	int count, page;

	Settings settings;
	bool first_run, startup, saver;
	/* As they were before the user changed them here; they can be changed elsewhere too. */
	bool startup_before, saver_before, lock_before, asked_to_update;
	int minutes_before;
	uint64_t seed; /* of the preview */
	Recent recent; /* those before it */
	Pattern before_click; /* what the preview showed before a tile was last clicked */
	Pattern shown;
	int monitors; /* one of MONITORS_VALUES */
	bool gallery_changed; /* its pictures are to be drawn again */
	uint64_t gallery[GALLERY_COUNT]; /* 0 where there's none */
	uint32_t *pictures[PICTURE_COUNT];
	SIZE sizes[PICTURE_COUNT];
} dialog;

static int px(int at_96) { return MulDiv(at_96, dialog.dpi, 96); }

/* --- Pictures, drawn by a thread of their own --- */

static struct {
	CRITICAL_SECTION lock;
	HANDLE thread, wake;
	bool quit, preview_wanted;
	int kinds_drawn, gallery_drawn;
	Pattern gallery[GALLERY_COUNT];
	bool in_gallery[GALLERY_COUNT];
	Pattern pattern;
	int size;
	SIZE screen, preview, tile;
} artist = {.kinds_drawn = KIND_COUNT, .gallery_drawn = GALLERY_COUNT};

/* A seed for each kind that makes a picture which shows well in a tile. */
static const uint32_t SEEDS[KIND_COUNT] = {2, 4, 7, 10, 3, 14, 11, 14, 7, 12, 10, 10, 2, 10, 10,
	14, 2, 14, 4, 7, 7, 7, 4, 10, 7, 16, 4, 12, 12};

/* Takes the next picture to draw; the preview goes first. False if there's none. */
static bool next_picture(int *number, Pattern *pattern, int *percent, SIZE *screen, SIZE *size) {
	if (artist.preview_wanted) {
		artist.preview_wanted = false;
		*number = PREVIEW;
		*pattern = artist.pattern;
		*percent = artist.size;
		*screen = artist.screen;
		*size = artist.preview;
		return true;
	}
	while (artist.kinds_drawn == KIND_COUNT && artist.gallery_drawn < GALLERY_COUNT) {
		int at = artist.gallery_drawn++;
		if (!artist.in_gallery[at]) continue;
		*number = GALLERY + at;
		*pattern = artist.gallery[at];
		*percent = artist.size;
		*screen = artist.screen;
		*size = artist.tile;
		return true;
	}
	if (artist.kinds_drawn == KIND_COUNT) return false;
	*number = KIND_ORDER[artist.kinds_drawn++];
	*pattern = pattern_random_of(SEEDS[*number], (enum Kind)*number);
	*percent = 160; /* or there'd be too much in it to see at this size */
	*screen = *size = artist.tile;
	return true;
}

static DWORD WINAPI draw_pictures(void *window) {
	for (;;) {
		int number = 0, percent = 100;
		Pattern pattern = {0};
		SIZE screen = {0}, size = {0};
		EnterCriticalSection(&artist.lock);
		bool quit = artist.quit, any = !quit && next_picture(&number, &pattern, &percent, &screen, &size);
		LeaveCriticalSection(&artist.lock);
		if (quit) return 0;
		if (!any) {
			WaitForSingleObject(artist.wake, INFINITE);
			continue;
		}
		uint32_t *pixels = malloc((size_t)size.cx * size.cy * 4);
		if (pixels && draw_preview_of(&pattern, percent, screen.cx, screen.cy, size.cx, size.cy, (uint8_t *)pixels) &&
			PostMessageW(window, PICTURE, (WPARAM)(number | size.cx << 8), (LPARAM)pixels))
			continue;
		free(pixels);
	}
}

static void start_artist(void) {
	InitializeCriticalSection(&artist.lock);
	artist.wake = CreateEventW(NULL, FALSE, FALSE, NULL);
	artist.thread = CreateThread(NULL, 0, draw_pictures, dialog.window, 0, NULL);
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

/* The main monitor, and how large it is when all of it has to fit in the preview's place. */
static SIZE screen_size(void) {
	SIZE screen = {GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
	if (screen.cx < 1 || screen.cy < 1) screen = (SIZE){1920, 1080};
	return screen;
}

static SIZE preview_size(void) {
	SIZE screen = screen_size(), most = {px(PREVIEW_W), px(PREVIEW_H)}, size = most;
	if ((int64_t)screen.cx * most.cy > (int64_t)screen.cy * most.cx) size.cy = MulDiv(most.cx, screen.cy, screen.cx);
	else size.cx = MulDiv(most.cy, screen.cx, screen.cy);
	if (size.cx < 1) size.cx = 1;
	if (size.cy < 1) size.cy = 1;
	return size;
}

static void want_pictures(bool kinds) {
	if (!artist.thread) return; /* it starts once the window has its size */
	EnterCriticalSection(&artist.lock);
	artist.pattern = look_colors(dialog.shown, &dialog.settings.look);
	artist.size = dialog.settings.look.size;
	artist.screen = screen_size();
	artist.preview = preview_size();
	artist.tile = (SIZE){px(TILE_W), px(TILE_PICTURE_H)};
	artist.preview_wanted = true;
	if (kinds) artist.kinds_drawn = 0;
	if (kinds || dialog.gallery_changed) {
		/* As they'd be drawn now: a seed that isn't kept exact follows the choices. */
		for (int i = 0; i < GALLERY_COUNT; i++) {
			uint64_t used;
			artist.in_gallery[i] = dialog.gallery[i] != 0;
			if (artist.in_gallery[i])
				artist.gallery[i] = look_colors(store_pick(&dialog.settings, dialog.gallery[i], &used), &dialog.settings.look);
		}
		artist.gallery_drawn = 0;
		dialog.gallery_changed = false;
	}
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

static void enable(int id, bool on) {
	HWND window = control_of(id)->window;
	if (!on && GetFocus() == window) SendMessageW(dialog.window, WM_NEXTDLGCTL, 0, FALSE);
	EnableWindow(window, on);
}

static void invalidate(int x, int y, int w, int h) {
	InvalidateRect(dialog.window, &(RECT){px(x), px(y), px(x + w), px(y + h)}, FALSE);
}

/* After any choice: shows what comes of it. */
static void show_choice(void) {
	const Settings *s = &dialog.settings;
	/* There has to be something to draw, and something to draw it in. */
	bool possible = s->kinds && (s->sets || s->made_up || s->own || s->accent);
	enable(IDOK, possible);
	enable(IDC_USE, possible && (dialog.first_run || FindWindowW(TRAY_CLASS, NULL)));
	enable(IDC_ANOTHER, possible);
	if (possible) {
		uint64_t used;
		dialog.shown = store_pick(s, dialog.seed, &used);
		repaint(IDC_HEART);
		for (int i = 0; i < GALLERY_COUNT; i++) repaint(IDC_RECENT + i);
		want_pictures(false);
	}
	invalidate(0, 0, RAIL, 230);
}

static void name_choice(int id);
static void fill_gallery(void);

/* Puts what's chosen into the controls. */
static void fill(void) {
	const Settings *s = &dialog.settings;
	for (int i = 0; i < KIND_COUNT; i++) tick(IDC_KINDS + i, s->kinds >> i & 1);
	for (int i = 0; i < SET_COUNT; i++) tick(IDC_SETS + i, s->sets >> i & 1);
	tick(IDC_SETS + SET_MADE_UP, s->made_up);
	tick(IDC_SETS + SET_OWN, s->own);
	tick(IDC_SETS + SET_ACCENT, s->accent);
	tick(IDC_LOCK, s->lock_screen);
	dialog.monitors = s->span ? ACROSS_ALL : s->one_for_all ? ALL_ALIKE : EACH_OWN;
	tick(IDC_NIGHT, s->night_dims);
	tick(IDC_HOTKEY, s->hotkey);
	name_choice(IDC_MONITORS);
	name_choice(IDC_FAVOURITES);
	tick(IDC_BATTERY, s->battery_waits);
	tick(IDC_STARTUP, dialog.startup);
	tick(IDC_SAVER, dialog.saver);
	name_choice(IDC_MINUTES);
	name_choice(IDC_SECONDS);
	name_choice(IDC_FADE);
	name_choice(IDC_SHAPE);
	SendMessageW(control_of(IDC_LOOK_SIZE)->window, TBM_SETPOS, TRUE, s->look.size);
	SendMessageW(control_of(IDC_BRIGHTNESS)->window, TBM_SETPOS, TRUE, s->look.brightness);
	SendMessageW(control_of(IDC_STRENGTH)->window, TBM_SETPOS, TRUE, s->look.strength);
	invalidate(LEFT, 0, ACROSS, HEIGHT);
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

/* The round mark of what's ticked. */
static void badge(Canvas *canvas, int x, int y) {
	int size = px(20);
	canvas_round(canvas, x, y, size, size, size / 2.0, dialog.colors.accent);
	icon(canvas, 0xe73e, (RECT){x, y, x + size, y + size}, dialog.small_icons, dialog.colors.on_accent);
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
	case IDC_FAVOURITES: return (List){FAVOURITES_VALUES, FAVOURITES_TEXT, FAVOURITES_CHOICES, &s->favourites};
	default: return (List){FADES, FADES_TEXT, FADES_COUNT, &s->fade_ms};
	}
}

static const wchar_t *choice_of(int id) {
	List list = list_of(id);
	for (int i = 0;; i++)
		if (list.values[i] == *list.chosen) return list.texts[i];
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

static void draw_kind(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	int number = control->id - IDC_KINDS, w = c->w, h = px(TILE_PICTURE_H);
	const uint32_t *picture = dialog.pictures[number];
	if (picture && dialog.sizes[number].cx == w && dialog.sizes[number].cy == h)
		canvas_picture(c, picture, 0, 0, w, h, px(6));
	else canvas_round(c, 0, 0, w, h, px(6), p->card);
	if (!state.ticked) {
		/* Faded, towards what's behind it. */
		GdiFlush();
		uint32_t behind = (uint32_t)GetRValue(p->page) << 16 | (uint32_t)GetGValue(p->page) << 8 | GetBValue(p->page);
		for (int i = 0; i < w * h; i++)
			c->pixels[i] = ((c->pixels[i] >> 2 & 0x3f3f3f) + (behind >> 1 & 0x7f7f7f) + (behind >> 2 & 0x3f3f3f));
	}
	if (state.ticked) {
		canvas_ring(c, 0, 0, w, h, px(6), px(2), p->accent);
		badge(c, w - px(25), px(5));
	} else canvas_ring(c, 0, 0, w, h, px(6), 1, state.hot ? p->faint : p->border);
	canvas_text(c, control->text, (RECT){0, h, w, c->h}, dialog.small, state.ticked ? p->text : p->faint,
		DT_CENTER | ONE_LINE);
}

/* The colours that a tile stands for, and how many. */
static int colors_of_tile(int number, COLORREF out[MOST_COLORS]) {
	Rgba made_up[4] = {0};
	int count = number < SET_COUNT ? SETS[number].count : 4;
	if (number == SET_MADE_UP) pattern_made_up_colors(dialog.seed, made_up);
	for (int i = 0; i < count; i++)
		out[i] = number == SET_OWN ? of_number(dialog.settings.own_colors[i]) :
			number == SET_ACCENT ? of_number(dialog.settings.accent_colors[i]) :
			number == SET_MADE_UP ? of_rgba(made_up[i]) : of_number(SETS[number].colors[i]);
	return count;
}

static void draw_set(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	COLORREF colors[MOST_COLORS];
	int count = colors_of_tile(control->id - IDC_SETS, colors), last = count - 1;
	int bar = px(30), w = c->w;
	card(c, 0, 0, w, c->h, state.down ? p->card_down : state.hot ? p->card_hot : p->card);
	/* Round at the ends and straight between. */
	int x = px(8), across = w - 2 * x, y = px(8);
	for (int i = 0; i < count; i++) {
		int from = x + across * i / count, to = x + across * (i + 1) / count, over = px(4);
		canvas_round(c, from, y, to - from, bar - y + px(4), i == 0 || i == last ? over : 0, colors[i]);
		if (i == 0) canvas_round(c, to - over, y, over, bar - y + px(4), 0, colors[i]);
		if (i == last) canvas_round(c, from, y, over, bar - y + px(4), 0, colors[i]);
	}
	canvas_text(c, control->text, (RECT){px(7), px(34), w - px(3), c->h - px(2)}, dialog.small,
		state.ticked ? p->text : p->faint, ONE_LINE);
	if (state.ticked) {
		canvas_ring(c, 0, 0, w, c->h, px(6), px(2), p->accent);
		badge(c, w - px(25), px(5));
	}
}

static void draw_own(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	canvas_fill(c, p->card);
	canvas_round(c, 0, 0, c->w, c->h, px(6), state.hot ? p->text : p->border);
	canvas_round(c, px(1), px(1), c->w - px(2), c->h - px(2), px(5),
		of_number(dialog.settings.own_colors[control->id - IDC_OWN]));
}

static void draw_line(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	COLORREF text = state.off ? p->off : p->text;
	card(c, 0, 0, c->w, c->h, state.off ? p->card : state.down ? p->card_down : state.hot ? p->card_hot : p->card);
	card_words(c, 0, 0, c->w - px(150), control->text, control->more, text);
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

/* A seed that gives the preview's pattern whatever is chosen later. */
static uint64_t preview_kept(void) {
	return seed_is_link(dialog.seed) ? dialog.seed : seed_exact(dialog.seed, dialog.shown.set);
}

static void draw_pick(Canvas *c, const Control *control, State state) {
	const Palette *p = &dialog.colors;
	int number = control->id - IDC_RECENT, w = c->w, h = c->h;
	const uint32_t *picture = dialog.pictures[GALLERY + number];
	if (picture && dialog.sizes[GALLERY + number].cx == w && dialog.sizes[GALLERY + number].cy == h)
		canvas_picture(c, picture, 0, 0, w, h, px(6));
	else canvas_round(c, 0, 0, w, h, px(6), p->card);
	uint64_t seed = dialog.gallery[number];
	bool shown = seed && (seed == dialog.seed || seed == preview_kept());
	if (shown) canvas_ring(c, 0, 0, w, h, px(6), px(2), p->accent);
	else canvas_ring(c, 0, 0, w, h, px(6), 1, state.hot ? p->text : p->border);
}

static void draw_heart(Canvas *c, State state) {
	const Palette *p = &dialog.colors;
	bool favourite = store_is_favourite(preview_kept());
	icon(c, favourite ? 0xeb52 : 0xeb51, (RECT){0, 0, c->w, c->h}, dialog.icons,
		favourite ? (state.hot ? p->accent_hot : p->accent) : state.hot ? p->text : p->faint);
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
		canvas_text(&canvas, control->text, area, control->id == IDC_LINJAL ? dialog.small : dialog.body,
			state.hot ? p->accent_hot : p->accent,
			DT_CENTER | ONE_LINE);
		break;
	case T_KIND: draw_kind(&canvas, control, state); break;
	case T_SET: draw_set(&canvas, control, state); break;
	case T_OWN: draw_own(&canvas, control, state); break;
	case T_PICK: draw_pick(&canvas, control, state); break;
	case T_HEART: draw_heart(&canvas, state); break;
	default: draw_line(&canvas, control, state);
	}
	if (state.focus) canvas_ring(&canvas, 0, 0, canvas.w, canvas.h, px(6), px(2), p->text);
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

static void draw_preview(Canvas *c) {
	const Palette *p = &dialog.colors;
	SIZE size = preview_size();
	int w = size.cx, h = size.cy, x = px(16) + (px(PREVIEW_W) - w) / 2, y = px(16) + (px(PREVIEW_H) - h) / 2;
	const uint32_t *picture = dialog.pictures[PREVIEW];
	if (picture && dialog.sizes[PREVIEW].cx == w && dialog.sizes[PREVIEW].cy == h)
		canvas_picture(c, picture, x, y, w, h, px(8));
	else canvas_round(c, x, y, w, h, px(8), p->card);
	canvas_ring(c, x, y, w, h, px(8), 1, p->border);
	wchar_t text[96];
	int set = dialog.shown.set;
	_snwprintf(text, ARRAYSIZE(text), L"%hs  \x00b7  %hs", KINDS[dialog.shown.kind].name,
		set == SET_ACCENT ? "Accent colour" : set == SET_OWN ? "Your colours" : set == SET_MADE_UP ? "Made-up colours" :
		set == SET_LINK ? "From a link" :
		set == SET_RETIRED ? WOODLAND.name : SETS[set].name);
	canvas_text(c, text, (RECT){px(16), px(193), px(16 + PREVIEW_W), px(215)}, dialog.small, p->faint, DT_CENTER | ONE_LINE);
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

#define OWN_Y 396 /* of the card with the user's colours */
#define RECENT_Y 92
#define FAVOURITES_Y 184

static void draw_gallery_words(Canvas *c) {
	const Palette *p = &dialog.colors;
	bool recent = false, favourites = false;
	for (int i = 0; i < GALLERY_COUNT; i++) (i < RECENT_SHOWN ? &recent : &favourites)[0] |= dialog.gallery[i] != 0;
	canvas_text(c, L"Shown lately", (RECT){px(LEFT), px(RECENT_Y - 28), px(LEFT + ACROSS), px(RECENT_Y - 6)},
		dialog.strong, p->text, ONE_LINE);
	canvas_text(c, L"Favourites", (RECT){px(LEFT), px(FAVOURITES_Y - 28), px(LEFT + ACROSS), px(FAVOURITES_Y - 6)},
		dialog.strong, p->text, ONE_LINE);
	if (!recent)
		canvas_text(c, L"Nothing yet.", (RECT){px(LEFT), px(RECENT_Y), px(LEFT + ACROSS), px(RECENT_Y + 52)},
			dialog.body, p->faint, ONE_LINE);
	if (!favourites)
		canvas_text(c, L"None yet. Press the heart under the preview, or choose Add to favourites in the tray's menu.",
			(RECT){px(LEFT), px(FAVOURITES_Y), px(LEFT + ACROSS), px(FAVOURITES_Y + 52)}, dialog.body, p->faint,
			DT_WORDBREAK);
	canvas_text(c, L"Click one to see it in the preview, double-click to use it.",
		(RECT){px(LEFT), px(FAVOURITES_Y + 124), px(LEFT + ACROSS), px(FAVOURITES_Y + 144)}, dialog.small, p->faint,
		ONE_LINE);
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
		draw_preview(&c);
		canvas_text(&c, PAGES[dialog.page].name, (RECT){px(LEFT), px(16), px(LEFT + 260), px(54)},
			dialog.title, p->text, ONE_LINE);
		canvas_text(&c, APP_NAME L" " APP_VERSION, (RECT){px(12), px(HEIGHT - 32), px(RAIL - 12), px(HEIGHT - 12)},
			dialog.small, p->faint, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		if (dialog.page == P_ADVANCED) draw_slider_cards(&c);
		if (dialog.page == P_GALLERY) draw_gallery_words(&c);
		if (dialog.page == P_COLORS) {
			card(&c, px(LEFT), px(OWN_Y), px(ACROSS), px(CARD_H), p->card);
			card_words(&c, px(LEFT), px(OWN_Y), px(260), L"Your colours", L"The background first", p->text);
		}
		BitBlt(dc, 0, 0, c.w, c.h, c.dc, 0, 0, SRCCOPY);
		canvas_free(&c);
	}
	EndPaint(dialog.window, &painting);
}

/* --- Making the window --- */

static void add(int id, enum Type type, int page, int x, int y, int w, int h, const wchar_t *text,
	const wchar_t *more) {
	if (dialog.count == MOST_CONTROLS) return;
	bool ticks = type == T_KIND || type == T_SET || type == T_SWITCH;
	bool tile = type == T_KIND || type == T_SET || type == T_PICK;
	DWORD style = WS_CHILD | (type == T_PAGE ? BS_AUTORADIOBUTTON : ticks ? BS_AUTOCHECKBOX :
		id == IDOK ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
	if (type == T_SLIDER) style = WS_CHILD | TBS_HORZ | TBS_NOTICKS | TBS_FIXEDLENGTH;
	if (type != T_PAGE || id == IDC_PAGES) style |= WS_TABSTOP | WS_GROUP;
	if (tile) style |= BS_NOTIFY; /* to hear of double clicks */
	HWND window = CreateWindowExW(0, type == T_SLIDER ? TRACKBAR_CLASSW : L"BUTTON", text, style, 0, 0, 0, 0,
		dialog.window, (HMENU)(INT_PTR)id, dialog.instance, NULL);
	dialog.controls[dialog.count++] = (Control){id, type, page, x, y, w, h, text, more, window};
}

static void add_slider(int id, int y, const wchar_t *text, const wchar_t *more, int least, int most) {
	add(id, T_SLIDER, P_ADVANCED, LEFT + 218, y + 18, 186, 32, text, more);
	HWND window = control_of(id)->window;
	SendMessageW(window, TBM_SETRANGE, FALSE, MAKELPARAM(least, most));
	SendMessageW(window, TBM_SETPAGESIZE, 0, 10);
	SendMessageW(window, TBM_SETLINESIZE, 0, 5);
}

static const wchar_t *wide(const char *name, int number) {
	static wchar_t names[KIND_COUNT + SET_COUNT][24];
	_snwprintf(names[number], 24, L"%hs", name);
	return names[number];
}

/* In the order that the Tab key goes through them. */
static void add_all(void) {
	add(IDC_ANOTHER, T_BUTTON, P_ALWAYS, 16, 222, 150, 32, L"Another", NULL);
	add(IDC_USE, T_BUTTON, P_ALWAYS, 174, 222, 150, 32, L"Use this", NULL);
	add(IDC_HEART, T_HEART, P_ALWAYS, RAIL - 50, 188, 30, 30, L"Favourite", NULL);
	for (int i = 0; i < PAGE_COUNT; i++)
		add(IDC_PAGES + i, T_PAGE, P_ALWAYS, 12, 270 + i * 40, RAIL - 24, 38, PAGES[i].name, NULL);
	add(IDC_LINJAL, T_LINK, P_ALWAYS, 12, HEIGHT - 60, RAIL - 24, 28,
		L"Patterns from Linjal by Leon San Jos\x00e9 Larsson", NULL);

	const int right = LEFT + ACROSS;
	add(IDC_ALL_KINDS, T_LINK, P_PATTERNS, right - 154, 22, 84, 28, L"Select all", NULL);
	add(IDC_NO_KINDS, T_LINK, P_PATTERNS, right - 64, 22, 64, 28, L"Clear", NULL);
	for (int i = 0; i < KIND_COUNT; i++)
		add(IDC_KINDS + KIND_ORDER[i], T_KIND, P_PATTERNS, LEFT + i % TILES * (TILE_W + 8),
			72 + i / TILES * (TILE_H + 10), TILE_W, TILE_H, wide(KINDS[KIND_ORDER[i]].name, i), NULL);

	add(IDC_ALL_SETS, T_LINK, P_COLORS, right - 154, 22, 84, 28, L"Select all", NULL);
	add(IDC_NO_SETS, T_LINK, P_COLORS, right - 64, 22, 64, 28, L"Clear", NULL);
	for (int i = 0; i < SET_COUNT + 3; i++)
		add(IDC_SETS + i, T_SET, P_COLORS, LEFT + i % SETS_ACROSS * (SET_W + 8),
			72 + i / SETS_ACROSS * (SET_H + 10), SET_W, SET_H,
			i == SET_MADE_UP ? L"Made-up" : i == SET_OWN ? L"Your colours" :
			i == SET_ACCENT ? L"Accent colour" : wide(SETS[i].name, KIND_COUNT + i), NULL);
	static const wchar_t *const own[4] = {L"Background", L"Second colour", L"Third colour", L"Fourth colour"};
	for (int i = 0; i < 4; i++)
		add(IDC_OWN + i, T_OWN, P_COLORS, right - 196 + i * 46, OWN_Y + 11, 38, 38, own[i], NULL);

	add(IDC_MINUTES, T_CHOICE, P_SCHEDULE, LEFT, 72, ACROSS, CARD_H, L"Change the wallpaper every", NULL);
	add(IDC_MONITORS, T_CHOICE, P_SCHEDULE, LEFT, 140, ACROSS, CARD_H, L"With more than one monitor",
		L"One across all is a single picture");
	add(IDC_BATTERY, T_SWITCH, P_SCHEDULE, LEFT, 208, ACROSS, CARD_H, L"Wait while on battery",
		L"The wallpaper changes once you plug in");
	add(IDC_STARTUP, T_SWITCH, P_SCHEDULE, LEFT, 276, ACROSS, CARD_H, L"Start when I sign in", NULL);
	add(IDC_LOCK, T_SWITCH, P_SCHEDULE, LEFT, 344, ACROSS, CARD_H, L"Change the lock screen too",
		L"With a pattern of its own each time");
	static wchar_t taken[PATH_ROOM];
	store_get(L"state", L"hotkey-taken", taken);
	add(IDC_HOTKEY, T_SWITCH, P_SCHEDULE, LEFT, 412, ACROSS, CARD_H, L"Next wallpaper with Win+Alt+N",
		*taken ? L"Another app has these keys now" : L"From anywhere");

	add(IDC_SAVER, T_SWITCH, P_SAVER, LEFT, 72, ACROSS, CARD_H, L"Use as my screensaver",
		L"Windows asks for approval");
	add(IDC_SECONDS, T_CHOICE, P_SAVER, LEFT, 140, ACROSS, CARD_H, L"Change the pattern every", NULL);
	add(IDC_FADE, T_CHOICE, P_SAVER, LEFT, 208, ACROSS, CARD_H, L"Fade from one to the next", NULL);
	add(IDC_WAIT_TIME, T_ACTION, P_SAVER, LEFT, 276, ACROSS, CARD_H, L"When it starts",
		L"Opens Windows' screensaver settings");

	static const wchar_t *const recent[RECENT_SHOWN] = {L"Shown lately 1", L"Shown lately 2", L"Shown lately 3",
		L"Shown lately 4", L"Shown lately 5", L"Shown lately 6"};
	static wchar_t favourite_names[FAVOURITES_MOST][16];
	for (int i = 0; i < GALLERY_COUNT; i++) {
		bool late = i < RECENT_SHOWN;
		int at = late ? i : i - RECENT_SHOWN;
		if (!late) _snwprintf(favourite_names[at], 16, L"Favourite %d", at + 1);
		add(IDC_RECENT + i, T_PICK, P_GALLERY, LEFT + at % TILES * (TILE_W + 8),
			(late ? RECENT_Y : FAVOURITES_Y + at / TILES * (TILE_PICTURE_H + 8)), TILE_W, TILE_PICTURE_H,
			late ? recent[at] : favourite_names[at], NULL);
	}
	add(IDC_FAVOURITES, T_CHOICE, P_GALLERY, LEFT, 344, ACROSS, CARD_H, L"Bring back favourites",
		L"In place of a new pattern");
	add(IDC_OPEN_LINK, T_ACTION, P_GALLERY, LEFT, 412, ACROSS, CARD_H, L"Open a copied Linjal link",
		L"Shows its pattern in the preview");

	add_slider(IDC_LOOK_SIZE, 72, L"Pattern size", L"Finer or larger shapes", SIZE_LEAST, SIZE_MOST);
	add_slider(IDC_BRIGHTNESS, 140, L"Brightness", L"Dimmer is easier on the eyes", BRIGHTNESS_LEAST, BRIGHTNESS_MOST);
	add_slider(IDC_STRENGTH, 208, L"Colour strength", L"From grey to vivid", STRENGTH_LEAST, STRENGTH_MOST);
	add(IDC_USUAL, T_LINK, P_ADVANCED, right - 80, 22, 80, 28, L"Defaults", NULL);
	add(IDC_NIGHT, T_SWITCH, P_ADVANCED, LEFT, 276, ACROSS, CARD_H, L"Dimmer at night",
		L"From 8 pm to 7 am");
	add(IDC_SHAPE, T_CHOICE, P_ADVANCED, LEFT, 344, ACROSS, CARD_H, L"Saved picture shape",
		L"How Save this picture draws it, in 8K");
	add(IDC_REMOVE, T_ACTION, P_ADVANCED, LEFT, 412, ACROSS, CARD_H, L"Remove Skifte...",
		L"Puts your earlier wallpaper back");

	add(IDOK, T_MAIN, P_ALWAYS, right - 228, HEIGHT - 50, 110, 32, L"Save", NULL);
	add(IDCANCEL, T_BUTTON, P_ALWAYS, right - 110, HEIGHT - 50, 110, 32, L"Cancel", NULL);
}

static void show_page(int page) {
	dialog.page = page;
	for (int i = 0; i < PAGE_COUNT; i++) tick(IDC_PAGES + i, i == page);
	for (int i = 0; i < dialog.count; i++) {
		const Control *c = &dialog.controls[i];
		bool empty = c->type == T_PICK && !dialog.gallery[c->id - IDC_RECENT];
		ShowWindow(c->window, (c->page == P_ALWAYS || c->page == page) && !empty ? SW_SHOWNA : SW_HIDE);
	}
	invalidate(RAIL, 0, WIDTH - RAIL, HEIGHT);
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
	for (int i = 0; i < dialog.count; i++) {
		const Control *c = &dialog.controls[i];
		SetWindowPos(c->window, NULL, px(c->x), px(c->y), px(c->w), px(c->h), SWP_NOZORDER | SWP_NOACTIVATE);
		if (c->type == T_SLIDER) SendMessageW(c->window, TBM_SETTHUMBLENGTH, (WPARAM)px(20), 0);
	}
	RedrawWindow(dialog.window, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

/* Sizes the window for its monitor, and puts it where Windows says or else in the middle. */
static void place_window(int dpi, const RECT *place) {
	MONITORINFO monitor = {.cbSize = sizeof monitor};
	GetMonitorInfoW(place ? MonitorFromRect(place, MONITOR_DEFAULTTONEAREST) :
		MonitorFromWindow(dialog.window, MONITOR_DEFAULTTONEAREST), &monitor);
	RECT work = monitor.rcWork;
	/* Smaller than the user's text size asks for if it wouldn't fit. */
	int tall = MulDiv(work.bottom - work.top, 96, HEIGHT + 40), across = MulDiv(work.right - work.left, 96, WIDTH + 16);
	if (dpi > tall) dpi = tall;
	if (dpi > across) dpi = across;
	dialog.dpi = dpi;
	RECT size = {0, 0, px(WIDTH), px(HEIGHT)};
	AdjustWindowRectExForDpi(&size, (DWORD)GetWindowLongPtrW(dialog.window, GWL_STYLE), FALSE,
		(DWORD)GetWindowLongPtrW(dialog.window, GWL_EXSTYLE), GetDpiForWindow(dialog.window));
	int w = size.right - size.left, h = size.bottom - size.top;
	int x = place ? place->left : (work.left + work.right - w) / 2;
	int y = place ? place->top : (work.top + work.bottom - h) / 2;
	SetWindowPos(dialog.window, NULL, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
	take_looks();
}

static void start(void) {
	dialog.first_run = !store_exists() && !install_is_screensaver_file();
	dialog.settings = store_load();
	dialog.minutes_before = dialog.settings.wallpaper_minutes;
	dialog.lock_before = dialog.settings.lock_screen;
	dialog.startup = dialog.startup_before = install_startup_get();
	dialog.saver = dialog.saver_before = install_saver_get();
	if (!store_any_seed(&dialog.seed)) dialog.seed = store_new_seed();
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
	_snwprintf(text, ARRAYSIZE(text), L"The screensaver is off, but its file is still there, as "
		L"deleting it wasn't approved:\n\n%ls\n\nYou can delete it yourself.", path);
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
		say(window, L"Skifte is running from a temporary folder, perhaps from inside a zip, so it can't "
			L"start when you sign in.\n\nQuit Skifte, move Skifte.exe to a folder where it can stay, "
			L"and start it from there.", MB_ICONINFORMATION);
		dialog.startup = false;
		tick(IDC_STARTUP, false);
		return false;
	}
	/* The screensaver first, as the user may not approve, and then nothing should be changed. */
	if (new_saver) {
		if (!install_saver_set(saver)) {
			say(window, L"The screensaver wasn't changed. Windows needs an administrator's approval to "
				L"put it with its own screensavers.", MB_ICONWARNING);
			return false;
		}
		if (!saver) say_if_left(window);
	} else if (!dialog.asked_to_update && install_saver_get() && install_saver_is_old()) {
		dialog.asked_to_update = true;
		install_saver_set(true); /* if it isn't approved, the older version goes on working */
	}
	dialog.saver_before = saver;
	if (new_startup && !install_startup_set(startup)) {
		say(window, L"Windows didn't let Skifte change what starts when you sign in.", MB_ICONWARNING);
		return false;
	}
	dialog.startup_before = startup;
	/* The tray's menu changes these two. */
	Settings now = store_load(), *s = &dialog.settings;
	s->paused = now.paused;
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
	return true;
}

static void tell_tray(UINT message, WPARAM w, LPARAM l) {
	HWND tray = FindWindowW(TRAY_CLASS, NULL);
	if (tray) PostMessageW(tray, message, w, l);
}

void tell_lock_screen(HWND owner, enum Restore restored) {
	if (restored == RESTORED) return;
	say(owner, restored == RESTORE_FAILED ?
		L"Your earlier lock screen picture couldn't be put back. It's kept in the folder "
		L"%LOCALAPPDATA%\\Skifte, and you can choose it in the lock screen settings." :
		L"Your lock screen has its earlier picture again, but Windows doesn't let apps turn Spotlight back "
		L"on. You can do it in the lock screen settings.", MB_ICONINFORMATION);
	ShellExecuteW(NULL, L"open", L"ms-settings:lockscreen", NULL, NULL, SW_SHOWNORMAL);
}

/* True if it's all gone. */
static bool take_away(HWND owner) {
	if (MessageBoxW(owner,
			L"Remove Skifte? This restores your earlier wallpaper and screensaver and deletes "
			L"Skifte's settings.",
			APP_TITLE, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
		return false;
	enum Restore lock_screen = RESTORED;
	enum Restore restored = com_start() ? install_remove(&lock_screen) : RESTORE_FAILED;
	if (restored == RESTORE_FAILED) {
		say(owner, L"Your earlier wallpaper couldn't be restored, so Skifte's settings were kept. "
			L"You can choose a wallpaper in the background settings and try again.", MB_ICONWARNING);
		return false;
	}
	say_if_left(owner);
	tell_lock_screen(owner, lock_screen);
	if (restored == RESTORED_NOT_SPOTLIGHT) {
		say(owner, L"Windows doesn't let apps turn Spotlight back on. You can do it in the "
			L"background settings.", MB_ICONINFORMATION);
		ShellExecuteW(NULL, L"open", L"ms-settings:personalization-background", NULL, NULL,
			SW_SHOWNORMAL);
	}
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

/* Saves, and puts the preview on the desktop. True if the window is done with. */
static bool use_preview(void) {
	if (!save()) return false;
	if (dialog.first_run) store_set_wanted(dialog.seed); /* the tray is waiting for the window to close */
	else tell_tray(TRAY_NEXT, 1, (LPARAM)dialog.seed);
	return dialog.first_run;
}

/* --- What the user does --- */

static void choose_from_list(int id) {
	List list = list_of(id);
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

static void choose_color(int number) {
	static COLORREF custom[16];
	uint32_t *color = &dialog.settings.own_colors[number];
	for (int i = 0; i < 4; i++) custom[i] = of_number(dialog.settings.own_colors[i]);
	CHOOSECOLORW choose = {.lStructSize = sizeof choose, .hwndOwner = dialog.window,
		.rgbResult = of_number(*color), .lpCustColors = custom, .Flags = CC_RGBINIT | CC_FULLOPEN};
	HMODULE library = LoadLibraryExW(L"comdlg32.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	BOOL(WINAPI *ask)(CHOOSECOLORW *) = library ? (void *)GetProcAddress(library, "ChooseColorW") : NULL;
	if (!ask || !ask(&choose)) return;
	COLORREF c = choose.rgbResult;
	*color = (uint32_t)GetRValue(c) << 16 | (uint32_t)GetGValue(c) << 8 | GetBValue(c);
	dialog.settings.own = true;
	tick(IDC_SETS + SET_OWN, true);
	repaint(IDC_SETS + SET_OWN);
	repaint(IDC_OWN + number);
	show_choice();
}

static void set_bit(uint32_t *bits, int number, bool on) {
	*bits = on ? *bits | 1u << number : *bits & ~(1u << number);
}

/* True if it was a choice among the patterns and colours, or one of the switches. */
static bool ticked(int id, bool on) {
	Settings *s = &dialog.settings;
	if (id >= IDC_KINDS && id < IDC_SETS + SET_COUNT + 3) dialog.before_click = dialog.shown;
	if (id >= IDC_KINDS && id < IDC_KINDS + KIND_COUNT) set_bit(&s->kinds, id - IDC_KINDS, on);
	else if (id >= IDC_SETS && id < IDC_SETS + SET_COUNT) set_bit(&s->sets, id - IDC_SETS, on);
	else if (id == IDC_SETS + SET_MADE_UP) s->made_up = on;
	else if (id == IDC_SETS + SET_OWN) s->own = on;
	else if (id == IDC_SETS + SET_ACCENT) s->accent = on;
	else {
		if (id == IDC_NIGHT) s->night_dims = on;
		else if (id == IDC_HOTKEY) s->hotkey = on;
		else if (id == IDC_LOCK) s->lock_screen = on;
		else if (id == IDC_BATTERY) s->battery_waits = on;
		else if (id == IDC_STARTUP) dialog.startup = on;
		else if (id == IDC_SAVER) dialog.saver = on;
		else return false;
		return true;
	}
	show_choice();
	return true;
}

/* A double click on a pattern or colours: the preview takes it, keeping the rest of what it showed.
 * The first click has turned the tile over already; it stays chosen. */
static void double_clicked(int id) {
	if (id >= IDC_RECENT && id < IDC_RECENT + GALLERY_COUNT) {
		if (dialog.gallery[id - IDC_RECENT] && use_preview()) EndDialog(dialog.window, IDOK);
		return;
	}
	bool kind = id >= IDC_KINDS && id < IDC_KINDS + KIND_COUNT, set = id >= IDC_SETS && id < IDC_SETS + SET_COUNT + 3;
	if (!kind && !set) return;
	Pattern was = dialog.before_click;
	tick(id, true);
	ticked(id, true);
	recent_add(&dialog.recent, dialog.seed);
	settings_pick_like(&dialog.settings, kind ? id - IDC_KINDS : (int)was.kind, set ? id - IDC_SETS : was.set,
		store_new_seed(), &dialog.seed);
	repaint(IDC_SETS + SET_MADE_UP);
	show_choice();
}

/* What the gallery shows: what's been on the desktop lately, and the favourites. */
static void fill_gallery(void) {
	uint64_t seeds[HISTORY_MOST], favourites[FAVOURITES_MOST];
	int count = store_any_history(seeds), favourite_count = store_favourites(favourites);
	memset(dialog.gallery, 0, sizeof dialog.gallery);
	for (int i = 0; i < RECENT_SHOWN && i < count; i++) dialog.gallery[i] = seeds[i];
	for (int i = 0; i < favourite_count; i++) dialog.gallery[RECENT_SHOWN + i] = favourites[i];
	dialog.gallery_changed = true;
	want_pictures(false);
	show_page(dialog.page);
}

/* The preview shows another. */
static void preview(uint64_t seed) {
	recent_add(&dialog.recent, dialog.seed);
	dialog.seed = seed;
	repaint(IDC_SETS + SET_MADE_UP);
	show_choice();
}

static void set_favourite(uint64_t seed, bool on) {
	uint64_t favourites[FAVOURITES_MOST + 1];
	int count = store_favourites(&favourites[1]), kept = 0;
	if (on) favourites[kept++] = seed;
	for (int i = 1; i <= count; i++)
		if (favourites[i] != seed) favourites[kept++] = favourites[i];
	store_set_favourites(favourites, kept);
	fill_gallery();
	repaint(IDC_HEART);
}

static void gallery_menu(HWND window) {
	int id = GetDlgCtrlID(window), number = id - IDC_RECENT;
	if (number < 0 || number >= GALLERY_COUNT || !dialog.gallery[number]) return;
	uint64_t seed = dialog.gallery[number];
	bool favourite = number >= RECENT_SHOWN || store_is_favourite(seed);
	RECT at;
	GetWindowRect(window, &at);
	HMENU menu = CreatePopupMenu();
	AppendMenuW(menu, MF_STRING, 1, L"Show in the preview");
	AppendMenuW(menu, MF_STRING, 2, L"Use as my wallpaper");
	AppendMenuW(menu, MF_STRING, 3, favourite ? L"Remove from favourites" : L"Add to favourites");
	int chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, at.left + px(8), at.bottom - px(8), 0,
		dialog.window, NULL);
	DestroyMenu(menu);
	if (chosen == 1 || chosen == 2) preview(seed);
	if (chosen == 2 && use_preview()) EndDialog(dialog.window, IDOK);
	if (chosen == 3) {
		uint64_t used;
		Pattern p = store_pick(&dialog.settings, seed, &used);
		set_favourite(seed_is_link(seed) || seed_set_of(seed) >= 0 ? seed : seed_exact(used, p.set), !favourite);
	}
}

static void open_copied_link(void) {
	uint64_t seed;
	if (desktop_link_copied(&seed)) preview(seed);
	else say(dialog.window, L"There's no link to a Linjal pattern on the clipboard. Copy one on linjal.app, "
		L"then try again.", MB_ICONINFORMATION);
}

static void command(int id) {
	Settings *s = &dialog.settings, usual = settings_default();
	if (ticked(id, IsDlgButtonChecked(dialog.window, id) == BST_CHECKED)) return;
	if (id >= IDC_PAGES && id < IDC_PAGES + PAGE_COUNT) {
		show_page(id - IDC_PAGES);
		return;
	}
	if (id >= IDC_OWN && id < IDC_OWN + 4) {
		choose_color(id - IDC_OWN);
		return;
	}
	if (id >= IDC_RECENT && id < IDC_RECENT + GALLERY_COUNT) {
		if (dialog.gallery[id - IDC_RECENT]) preview(dialog.gallery[id - IDC_RECENT]);
		return;
	}
	switch (id) {
	case IDOK:
		if (!save()) return;
		tell_tray(TRAY_RELOAD, 0, 0);
		/* The first wallpaper is the one that was shown. */
		if (dialog.first_run) store_set_wanted(dialog.seed);
		EndDialog(dialog.window, IDOK);
		return;
	case IDC_USE:
		if (use_preview()) EndDialog(dialog.window, IDOK);
		return;
	case IDCANCEL: EndDialog(dialog.window, IDCANCEL); return;
	case IDC_REMOVE:
		if (take_away(dialog.window)) EndDialog(dialog.window, IDCANCEL);
		return;
	case IDC_WAIT_TIME: open_wait_time(dialog.window); return;
	case IDC_LINJAL:
		ShellExecuteW(dialog.window, L"open", L"https://github.com/leonlarsson/linjal", NULL, NULL, SW_SHOWNORMAL);
		return;
	case IDC_MINUTES:
	case IDC_SECONDS:
	case IDC_SHAPE:
	case IDC_FADE:
	case IDC_FAVOURITES: choose_from_list(id); return;
	case IDC_MONITORS:
		choose_from_list(id);
		s->one_for_all = dialog.monitors != EACH_OWN;
		s->span = dialog.monitors == ACROSS_ALL;
		return;
	case IDC_HEART: set_favourite(preview_kept(), !store_is_favourite(preview_kept())); return;
	case IDC_OPEN_LINK: open_copied_link(); return;
	case IDC_ANOTHER:
		recent_add(&dialog.recent, dialog.seed);
		settings_pick_unlike(s, store_new_seed(), dialog.recent.seeds, dialog.recent.count, &dialog.seed);
		repaint(IDC_SETS + SET_MADE_UP);
		show_choice();
		return;
	case IDC_ALL_KINDS: s->kinds = usual.kinds; break;
	case IDC_NO_KINDS: s->kinds = 0; break;
	case IDC_ALL_SETS:
		s->sets = usual.sets;
		s->made_up = s->own = s->accent = true;
		break;
	case IDC_NO_SETS:
		s->sets = 0;
		s->made_up = s->own = s->accent = false;
		break;
	case IDC_USUAL: s->look = usual.look; break;
	default: return;
	}
	fill();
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

static void keep_picture(int number, int w, uint32_t *pixels) {
	free(dialog.pictures[number]);
	dialog.pictures[number] = pixels;
	dialog.sizes[number] = (SIZE){w, number == PREVIEW ? preview_size().cy : px(TILE_PICTURE_H)};
	if (number == PREVIEW) invalidate(0, 0, RAIL, 220);
	else if (number >= GALLERY) repaint(IDC_RECENT + number - GALLERY);
	else repaint(IDC_KINDS + number);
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
	HWND window = draw->hdr.hwndFrom;
	bool keys = !(SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
	draw_control(draw->hdc, c, (State){.hot = draw->uItemState & CDIS_HOT,
		.down = draw->uItemState & CDIS_SELECTED, .off = !IsWindowEnabled(window),
		.ticked = SendMessageW(window, BM_GETCHECK, 0, 0) == BST_CHECKED,
		.focus = keys && GetFocus() == window});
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
	case WM_COMMAND:
		if (HIWORD(w) == BN_CLICKED) command(LOWORD(w));
		else if (HIWORD(w) == BN_DOUBLECLICKED) double_clicked(LOWORD(w));
		return TRUE;
	case WM_HSCROLL: slid((HWND)l); return TRUE;
	case WM_CONTEXTMENU: gallery_menu((HWND)w); return TRUE;
	case PICTURE: keep_picture(w & 0xff, (int)(w >> 8), (uint32_t *)l); return TRUE;
	case WM_DPICHANGED:
		place_window(LOWORD(w), (const RECT *)l);
		want_pictures(true);
		return TRUE;
	case WM_SETTINGCHANGE:
	case WM_SYSCOLORCHANGE:
		if (message == WM_SYSCOLORCHANGE || (l && lstrcmpiW((const wchar_t *)l, L"ImmersiveColorSet") == 0)) {
			take_looks();
			ui_accent_shades(dialog.settings.accent_colors);
			if (dialog.settings.accent) show_choice();
		}
		return TRUE;
	case WM_DESTROY: stop_artist(); return TRUE;
	}
	return FALSE;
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
	INT_PTR done = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_SETTINGS), owner, on_message,
		(LPARAM)instance);
	return done > 0 ? EXIT_DONE : EXIT_FAILED;
}
