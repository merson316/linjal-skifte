#ifndef RASTER_H
#define RASTER_H
#include <stdbool.h>
#include <stdint.h>

#include "scene.h"

#define RASTER_MOST 16384 /* the longest side drawn, in pixels */

/* Draws a scene to fill the pixels: four bytes each (blue, green, red, 255), top row first.
 * False if the size is out of range or memory runs out. */
bool raster_draw(const Scene *scene, int width, int height, uint8_t *pixels);

/* Draws a pattern, laid out as on a screen 1080 pixels on its shorter side and then scaled,
 * so it looks the same on every screen. */
bool draw_pattern(const Pattern *pattern, int width, int height, uint8_t *pixels);

/* The same with everything in it larger or smaller, in percent. */
bool draw_pattern_sized(const Pattern *pattern, int percent, int width, int height, uint8_t *pixels);

/* The same in another size: what a screen of the first size would show, drawn in the second. */
bool draw_preview_of(const Pattern *pattern, int percent, int screen_w, int screen_h, int width,
	int height, uint8_t *pixels);

/* How a pattern is laid out for a screen: the size of its box, and the pattern that goes in it. */
Pattern layout_of(const Pattern *pattern, int percent, int screen_w, int screen_h, double *w,
	double *h);

#endif
