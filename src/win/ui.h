#ifndef UI_H
#define UI_H
#include "app.h"

#include <stdbool.h>
#include <stdint.h>

/* Drawing in the manner of Windows 11, without any library for it. Colours are COLORREF. */

typedef struct {
	bool dark, contrast;
	COLORREF page, rail, card, card_hot, card_down, border, text, faint, off;
	COLORREF accent, accent_hot, accent_down, on_accent, link;
} Palette;

/* As the user has Windows: light, dark or a high contrast theme, and the accent colour. */
Palette ui_palette(void);

/* Whether Windows has apps dark. */
bool ui_is_dark(void);

/* Four shades of the accent colour as 0xrrggbb, dark first. Left alone if Windows has none. */
void ui_accent_shades(uint32_t shades[4]);

/* Whether Windows picks the accent colour from the wallpaper. */
bool ui_accent_follows_wallpaper(void);

/* Lets menus be dark when Windows is. False if they stay light. */
bool ui_dark_menus(void);

/* Makes a window's title bar go with the palette. */
void ui_title_bar(HWND window, const Palette *palette);

/* Pixels in memory to draw to, and then to show all at once. */
typedef struct {
	HDC dc;
	HBITMAP bitmap, before;
	uint32_t *pixels; /* 0x00rrggbb, top row first */
	int w, h;
} Canvas;

bool canvas_make(Canvas *canvas, int w, int h);
void canvas_free(Canvas *canvas);
void canvas_fill(Canvas *canvas, COLORREF color);

/* A rectangle with round corners and smooth edges, which may lie between pixels. */
void canvas_round(Canvas *canvas, double x, double y, double w, double h, double radius,
	COLORREF color);
void canvas_ring(Canvas *canvas, double x, double y, double w, double h, double radius,
	double thick, COLORREF color);

/* A picture of exactly w by h with its corners rounded off. */
void canvas_picture(Canvas *canvas, const uint32_t *picture, int x, int y, int w, int h,
	double radius);

void canvas_text(Canvas *canvas, const wchar_t *text, RECT place, HFONT font, COLORREF color,
	UINT how);

/* Fonts of a height in pixels. Free them with DeleteObject. */
HFONT ui_font(int height, int weight);
HFONT ui_icon_font(int height);

/* An icon from Windows' icon font, for a menu. Free it with DeleteObject. */
HBITMAP ui_menu_icon(wchar_t icon, int size, COLORREF color);

#endif
