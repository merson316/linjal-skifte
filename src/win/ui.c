#include "ui.h"

#include <math.h>
#include <string.h>

static HMODULE system_library(const wchar_t *name) {
	return LoadLibraryExW(name, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
}

/* --- Colours --- */

static double brightness_of(COLORREF c) {
	return 0.299 * GetRValue(c) + 0.587 * GetGValue(c) + 0.114 * GetBValue(c);
}

static COLORREF mix(COLORREF a, COLORREF b, int percent) {
	return RGB((GetRValue(a) * (100 - percent) + GetRValue(b) * percent) / 100,
		(GetGValue(a) * (100 - percent) + GetGValue(b) * percent) / 100,
		(GetBValue(a) * (100 - percent) + GetBValue(b) * percent) / 100);
}

static Palette contrast_palette(void) {
	COLORREF back = GetSysColor(COLOR_WINDOW), text = GetSysColor(COLOR_WINDOWTEXT);
	COLORREF accent = GetSysColor(COLOR_HIGHLIGHT);
	return (Palette){.dark = brightness_of(back) < 128, .contrast = true, .page = back, .rail = back,
		.card = back, .card_hot = back, .card_down = back, .border = text, .text = text, .faint = text,
		.off = GetSysColor(COLOR_GRAYTEXT), .accent = accent, .accent_hot = accent,
		.accent_down = accent, .on_accent = GetSysColor(COLOR_HIGHLIGHTTEXT),
		.link = GetSysColor(COLOR_HOTLIGHT)};
}

/* Windows keeps eight shades of the accent colour, from light to dark, as red, green, blue and
 * one more byte each. */
static COLORREF accent_shade(int shade, COLORREF otherwise) {
	BYTE shades[32];
	DWORD size = sizeof shades;
	if (RegGetValueW(HKEY_CURRENT_USER,
			L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette",
			RRF_RT_REG_BINARY, NULL, shades, &size) != ERROR_SUCCESS || size != sizeof shades)
		return otherwise;
	const BYTE *c = &shades[shade * 4];
	return RGB(c[0], c[1], c[2]);
}

void ui_accent_shades(uint32_t shades[4]) {
	static const int which[4] = {6, 3, 1, 0};
	for (int i = 0; i < 4; i++) {
		COLORREF c = accent_shade(which[i], CLR_INVALID);
		if (c == CLR_INVALID) return; /* they're kept together, so it's the first or none */
		shades[i] = (uint32_t)GetRValue(c) << 16 | (uint32_t)GetGValue(c) << 8 | GetBValue(c);
	}
}

bool ui_accent_follows_wallpaper(void) {
	DWORD follows = 0, size = sizeof follows;
	RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", L"AutoColorization",
		RRF_RT_REG_DWORD, NULL, &follows, &size);
	return follows != 0;
}

bool ui_is_dark(void) {
	DWORD light = 1, size = sizeof light;
	RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
		L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
	return !light;
}

Palette ui_palette(void) {
	HIGHCONTRASTW contrast = {.cbSize = sizeof contrast};
	if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof contrast, &contrast, 0) &&
		contrast.dwFlags & HCF_HIGHCONTRASTON)
		return contrast_palette();
	Palette p;
	if (!ui_is_dark())
		p = (Palette){.dark = false, .page = RGB(249, 249, 249), .rail = RGB(241, 241, 241),
			.card = RGB(255, 255, 255), .card_hot = RGB(246, 246, 246), .card_down = RGB(240, 240, 240),
			.border = RGB(226, 226, 226), .text = RGB(27, 27, 27), .faint = RGB(96, 96, 96),
			.off = RGB(160, 160, 160), .accent = accent_shade(4, RGB(0, 95, 184))};
	else
		p = (Palette){.dark = true, .page = RGB(39, 39, 39), .rail = RGB(32, 32, 32),
			.card = RGB(50, 50, 50), .card_hot = RGB(58, 58, 58), .card_down = RGB(46, 46, 46),
			.border = RGB(64, 64, 64), .text = RGB(255, 255, 255), .faint = RGB(200, 200, 200),
			.off = RGB(120, 120, 120), .accent = accent_shade(1, RGB(96, 205, 255))};
	p.link = p.accent;
	p.accent_hot = mix(p.accent, p.page, 10);
	p.accent_down = mix(p.accent, p.page, 20);
	p.on_accent = brightness_of(p.accent) > 140 ? RGB(0, 0, 0) : RGB(255, 255, 255);
	return p;
}

bool ui_dark_menus(void) {
	/* Windows has no documented way to ask for dark menus. This is the one that its own programs
	 * use, by number, there since version 1903; without it the menus are just light. */
	static int(WINAPI *allow)(int);
	static void(WINAPI *look_again)(void);
	static void(WINAPI *forget_menus)(void);
	static bool asked;
	if (!asked) {
		asked = true;
		HMODULE kernel = GetModuleHandleW(L"ntdll.dll"), theme = system_library(L"uxtheme.dll");
		LONG(WINAPI *version)(OSVERSIONINFOW *) =
			kernel ? (void *)GetProcAddress(kernel, "RtlGetVersion") : NULL;
		OSVERSIONINFOW os = {.dwOSVersionInfoSize = sizeof os};
		if (!theme || !version || version(&os) != 0 || os.dwBuildNumber < 18362) return false;
		look_again = (void *)GetProcAddress(theme, MAKEINTRESOURCEA(104));
		allow = (void *)GetProcAddress(theme, MAKEINTRESOURCEA(135));
		forget_menus = (void *)GetProcAddress(theme, MAKEINTRESOURCEA(136));
	}
	if (!allow || !look_again || !forget_menus) return false;
	/* Each time, as the user may have changed between light and dark since the last. */
	allow(1);
	look_again();
	forget_menus();
	return true;
}

void ui_title_bar(HWND window, const Palette *palette) {
	HMODULE dwm = system_library(L"dwmapi.dll");
	HRESULT(WINAPI *set)(HWND, DWORD, const void *, DWORD) =
		dwm ? (void *)GetProcAddress(dwm, "DwmSetWindowAttribute") : NULL;
	if (!set) return;
	/* DWMWA_USE_IMMERSIVE_DARK_MODE and, in Windows 11, DWMWA_CAPTION_COLOR. */
	BOOL dark = palette->dark;
	set(window, 20, &dark, sizeof dark);
	COLORREF color = palette->contrast ? 0xffffffff : palette->rail;
	set(window, 35, &color, sizeof color);
}

/* --- Canvas --- */

static uint32_t of_color(COLORREF c) {
	return (uint32_t)GetRValue(c) << 16 | (uint32_t)GetGValue(c) << 8 | GetBValue(c);
}

bool canvas_make(Canvas *canvas, int w, int h) {
	*canvas = (Canvas){.w = w, .h = h};
	if (w < 1 || h < 1) return false;
	BITMAPINFO info = {.bmiHeader = {.biSize = sizeof info.bmiHeader, .biWidth = w, .biHeight = -h,
		.biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB}};
	void *pixels = NULL;
	canvas->dc = CreateCompatibleDC(NULL);
	canvas->bitmap = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
	canvas->pixels = pixels;
	if (!canvas->dc || !canvas->bitmap) {
		canvas_free(canvas);
		return false;
	}
	canvas->before = SelectObject(canvas->dc, canvas->bitmap);
	SetBkMode(canvas->dc, TRANSPARENT);
	return true;
}

void canvas_free(Canvas *canvas) {
	if (canvas->before) SelectObject(canvas->dc, canvas->before);
	if (canvas->dc) DeleteDC(canvas->dc);
	if (canvas->bitmap) DeleteObject(canvas->bitmap);
	*canvas = (Canvas){0};
}

void canvas_fill(Canvas *canvas, COLORREF color) {
	GdiFlush();
	uint32_t pixel = of_color(color);
	for (int i = 0; i < canvas->w * canvas->h; i++) canvas->pixels[i] = pixel;
}

static uint32_t blend(uint32_t under, uint32_t over, double share) {
	uint32_t part = (uint32_t)(share * 256 + 0.5), rest = 256 - part;
	uint32_t rb = ((under & 0xff00ff) * rest + (over & 0xff00ff) * part) >> 8 & 0xff00ff;
	uint32_t g = ((under & 0x00ff00) * rest + (over & 0x00ff00) * part) >> 8 & 0x00ff00;
	return rb | g;
}

static double held(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* How much of the pixel around a point is inside a round rectangle, 0 to 1. */
static double inside(double px, double py, double x, double y, double w, double h, double radius) {
	double dx = fabs(px - x - w / 2) - w / 2 + radius, dy = fabs(py - y - h / 2) - h / 2 + radius;
	double out = sqrt((dx > 0 ? dx * dx : 0) + (dy > 0 ? dy * dy : 0));
	double in = dx > dy ? dx : dy;
	return held(0.5 - (out + (in < 0 ? in : 0) - radius));
}

typedef struct {
	int left, top, right, bottom;
} Span;

static Span span_of(const Canvas *c, double x, double y, double w, double h) {
	Span s = {(int)floor(x), (int)floor(y), (int)ceil(x + w), (int)ceil(y + h)};
	if (s.left < 0) s.left = 0;
	if (s.top < 0) s.top = 0;
	if (s.right > c->w) s.right = c->w;
	if (s.bottom > c->h) s.bottom = c->h;
	return s;
}

void canvas_round(Canvas *canvas, double x, double y, double w, double h, double radius,
	COLORREF color) {
	GdiFlush();
	uint32_t over = of_color(color);
	Span s = span_of(canvas, x, y, w, h);
	for (int row = s.top; row < s.bottom; row++)
		for (int at = s.left; at < s.right; at++) {
			uint32_t *pixel = &canvas->pixels[row * canvas->w + at];
			*pixel = blend(*pixel, over, inside(at + 0.5, row + 0.5, x, y, w, h, radius));
		}
}

void canvas_ring(Canvas *canvas, double x, double y, double w, double h, double radius,
	double thick, COLORREF color) {
	GdiFlush();
	uint32_t over = of_color(color);
	Span s = span_of(canvas, x, y, w, h);
	double inner = radius > thick ? radius - thick : 0;
	for (int row = s.top; row < s.bottom; row++)
		for (int at = s.left; at < s.right; at++) {
			double share = inside(at + 0.5, row + 0.5, x, y, w, h, radius) -
				inside(at + 0.5, row + 0.5, x + thick, y + thick, w - 2 * thick, h - 2 * thick, inner);
			uint32_t *pixel = &canvas->pixels[row * canvas->w + at];
			if (share > 0) *pixel = blend(*pixel, over, share);
		}
}

void canvas_picture(Canvas *canvas, const uint32_t *picture, int x, int y, int w, int h,
	double radius) {
	GdiFlush();
	Span s = span_of(canvas, x, y, w, h);
	for (int row = s.top; row < s.bottom; row++)
		for (int at = s.left; at < s.right; at++) {
			uint32_t *pixel = &canvas->pixels[row * canvas->w + at];
			*pixel = blend(*pixel, picture[(row - y) * w + at - x] & 0xffffff,
				inside(at + 0.5, row + 0.5, x, y, w, h, radius));
		}
}

static void draw_text(HDC dc, const wchar_t *text, RECT place, HFONT font, COLORREF color, UINT how) {
	HGDIOBJ before = SelectObject(dc, font);
	SetTextColor(dc, color);
	DrawTextW(dc, text, -1, &place, how | DT_NOPREFIX);
	SelectObject(dc, before);
}

void canvas_text(Canvas *canvas, const wchar_t *text, RECT place, HFONT font, COLORREF color,
	UINT how) {
	LOGFONTW kind = {0};
	GetObjectW(font, sizeof kind, &kind);
	Canvas share;
	int w = place.right - place.left, h = place.bottom - place.top;
	if (kind.lfQuality == CLEARTYPE_QUALITY || !canvas_make(&share, w, h)) {
		draw_text(canvas->dc, text, place, font, color, how);
		return;
	}
	/* GDI makes grey-edged text far too thin when it's dark on light. So this takes how much white
	 * on black covers of each pixel, which has the weight of Windows 11's light text, and the
	 * square of that for dark text, which has the weight of its dark text. */
	bool dark = 2 * GetRValue(color) + 5 * GetGValue(color) + GetBValue(color) < 8 * 128;
	canvas_fill(&share, 0);
	draw_text(share.dc, text, (RECT){0, 0, w, h}, font, RGB(255, 255, 255), how);
	GdiFlush();
	uint32_t over = of_color(color);
	Span s = span_of(canvas, place.left, place.top, w, h);
	for (int row = s.top; row < s.bottom; row++)
		for (int at = s.left; at < s.right; at++) {
			uint32_t part = share.pixels[(row - place.top) * w + at - place.left] & 0xff;
			uint32_t *pixel = &canvas->pixels[row * canvas->w + at];
			double much = part / 255.0;
			if (part) *pixel = blend(*pixel, over, dark ? much * much : much);
		}
	canvas_free(&share);
}

/* --- Fonts --- */

static HFONT font_of(const wchar_t *name, int height, int weight, DWORD quality) {
	return CreateFontW(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, quality, DEFAULT_PITCH | FF_DONTCARE, name);
}

/* A font by its name, or NULL if Windows doesn't have it: it'd quietly give another. */
static HFONT font_if(const wchar_t *name, int height, int weight) {
	HFONT font = font_of(name, height, weight, ANTIALIASED_QUALITY);
	HDC dc = CreateCompatibleDC(NULL);
	HGDIOBJ before = SelectObject(dc, font);
	wchar_t got[LF_FACESIZE] = L"";
	GetTextFaceW(dc, LF_FACESIZE, got);
	SelectObject(dc, before);
	DeleteDC(dc);
	if (lstrcmpiW(got, name) == 0) return font;
	DeleteObject(font);
	return NULL;
}

HFONT ui_font(int height, int weight) {
	/* Windows 11's own font, with grey edges as in its own windows. Windows 10 has only the older
	 * one, which is made for ClearType's coloured edges and looks rough without them. */
	bool strong = weight >= 600;
	HFONT font = font_if(strong ? L"Segoe UI Variable Text Semibold" : L"Segoe UI Variable Text", height, weight);
	return font ? font : font_of(strong ? L"Segoe UI Semibold" : L"Segoe UI", height, weight, CLEARTYPE_QUALITY);
}

HFONT ui_icon_font(int height) {
	/* The first is Windows 11's and the second Windows 10's; they have the same icons. */
	HFONT font = font_if(L"Segoe Fluent Icons", height, FW_NORMAL);
	return font ? font : font_of(L"Segoe MDL2 Assets", height, FW_NORMAL, ANTIALIASED_QUALITY);
}

HBITMAP ui_menu_icon(wchar_t icon, int size, COLORREF color) {
	Canvas canvas;
	if (!canvas_make(&canvas, size, size)) return NULL;
	memset(canvas.pixels, 0, (size_t)size * size * 4);
	HFONT font = ui_icon_font(size);
	RECT all = {0, 0, size, size};
	canvas_text(&canvas, (wchar_t[]){icon, 0}, all, font, RGB(255, 255, 255),
		DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
	GdiFlush();
	/* White on black is how much of each pixel is covered; a menu wants that as the colour's
	 * opacity, with the colour already multiplied by it. */
	for (int i = 0; i < size * size; i++) {
		uint32_t share = canvas.pixels[i] & 0xff;
		canvas.pixels[i] = share << 24 | GetRValue(color) * share / 255 << 16 |
			GetGValue(color) * share / 255 << 8 | GetBValue(color) * share / 255;
	}
	DeleteObject(font);
	HBITMAP made = canvas.bitmap;
	SelectObject(canvas.dc, canvas.before);
	DeleteDC(canvas.dc);
	return made;
}
