#ifndef READOUTS_H
#define READOUTS_H

#include "basics.h"

/* What only Readouts goes by (ReadoutsSchema in Linjal's schema.ts). */
enum Instrument { READ_FIELD, READ_TRACE, READ_SWEEP, READ_MERGE, READ_LATTICE, READ_PUNCH, READ_STRATA, READ_APERTURE, READ_ORBITS, READ_SPECTRUM,
	READ_GLOBE, READ_FIGURE, READ_DRUM, READ_PHASES, READ_SKY, READ_SEEDHEAD, READ_LENS, READ_PENDULUM, READ_DIAL, READ_WAKE, READ_COIL, READ_CUBE,
	READ_GAUGES, READ_RELIEF, INSTRUMENTS };
enum { FRAMED_CORNERS, FRAMED_LINE, FRAMED_BOTH, FRAMED_RULER, FRAMED_CROSSES, FRAMED_NONE };
enum { CARD_PAPER, CARD_INK, CARD_ACCENT };
enum { MOST_CARDS = 48, MOST_COVERED = 150 /* times the whole picture, by cards and their echoes */ };

typedef struct {
	char id[ID_ROOM];
	int instrument, ground;
	double x, y, width, height, reading, color_shift, pace;
} ReadoutCard;

typedef struct {
	bool deals_cards; /* the style's own, as the seed has them: then `cards` aren't there */
	int instrument;   /* what every card shows, from 1; at 0 a mix */
	int frame, card_count;
	double gap, padding, captions, text_size, number_size, line_weight, detail, zoom, accent_share, mixed_grounds, grid_strength, echo_count,
		echo_step, overlap, wobble, stepped, twist, bulge, glow_strength;
	ReadoutCard cards[MOST_CARDS];
} Readouts;

extern const ReadoutCard USUAL_CARD;
extern const char *const CARD_FRAMES[6], *const CARD_GROUNDS[3];

#endif
