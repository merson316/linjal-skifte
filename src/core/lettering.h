#ifndef LETTERING_H
#define LETTERING_H

/* The letters of Nu Industrial as outlines: an SVG path in M, L and Q, 100 units to the em, y down
 * and standing on 0. */
enum { FONT_POSTER, FONT_GROTESK, FONT_MONO, FONT_COUNT };
enum { FIRST_LETTER = '-', LETTER_COUNT = 'Z' - '-' + 1 };

typedef struct {
	double advance; /* to where the next letter starts; 0 if there's no such letter */
	const char *path;
} Letter;

typedef struct {
	double cap_height;
	Letter letters[LETTER_COUNT];
} Font;

extern const Font FONTS[FONT_COUNT];

#endif
