#ifndef PNG_H
#define PNG_H
#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>

/* Reads a picture of any kind that Windows knows, made w by h large whatever its shape: blue, green,
 * red and one more for each pixel. Needs com_start first. */
bool picture_read(const wchar_t *path, uint8_t *pixels, int w, int h);

/* Writes pixels (blue, green, red, unused) to a PNG file. Needs com_start first. A file that
 * couldn't be finished is taken away again. */
bool png_write(const wchar_t *path, const uint8_t *pixels, int width, int height);

#endif
