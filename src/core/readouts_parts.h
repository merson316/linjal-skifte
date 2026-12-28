#ifndef READOUTS_PARTS_H
#define READOUTS_PARTS_H
#include "cards.h"

/* The instruments of Readouts. */

typedef struct {
	Pen *pen;
	Room box;
	double time, seed, detail, accent_share, thin, type;
	bool has_words;
	Inks inks;
	Rng rng;
} Sheet;

typedef struct {
	const char *title, *code;
	bool is_round;
	void (*draw)(Sheet *s, Fact *facts);
} Drawing;
extern const Drawing DRAWINGS[INSTRUMENTS];

/* What it reads: three facts. */
void instrument_draw(int instrument, Sheet sheet, Fact *facts);

#endif
