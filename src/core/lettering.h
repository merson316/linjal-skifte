#ifndef LETTERING_H
#define LETTERING_H
#include <stdint.h>

/* The letters of Nu Industrial as outlines, 1,000 units to the em, y down and standing on 0. Each is a row of steps, x
 * and y, from the point before, or from 0, 0 to the first. A step takes seven bits to a byte, the lowest first, and the
 * top bit says that more follow. The lowest bit of a step is its sign: 2n is n, and 2n - 1 is -n. That of x is times
 * four, plus what is drawn to the point. After TO_BEND are the point it bends towards and the one it ends in. */
enum { FONT_POSTER, FONT_GROTESK, FONT_MONO, FONT_COUNT };
enum { FIRST_LETTER = '-', LETTER_COUNT = 'Z' - '-' + 1 };

enum { TO_END, TO_START, TO_LINE, TO_BEND };

typedef struct {
	uint16_t advance; /* to where the next letter starts; 0 if there's no such letter */
	uint16_t steps;   /* where in LETTER_STEPS it starts */
} Letter;

typedef struct {
	uint16_t cap_height;
	Letter letters[LETTER_COUNT];
} Font;

extern const Font FONTS[FONT_COUNT];
extern const uint8_t LETTER_STEPS[];

#endif
