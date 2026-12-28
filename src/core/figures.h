#ifndef FIGURES_H
#define FIGURES_H

#include "basics.h"

/* What only Figures goes by (FiguresSchema in Linjal's schema.ts). Frames and grounds are those of Readouts. */
enum { FIG_ROSETTE, FIG_RINGS, FIG_NESTED, FIG_BLOCKS, FIG_DOTS, FIG_PLEATS, FIG_ORB, FIG_KNOT, FIG_WHORL, FIG_BURST, FIG_STACK, FIG_SLATS, FIG_MOIRE,
	FIG_EMBLEM, FIGURE_KINDS };
enum { WORD_AUTO, WORD_NONE, WORD_FIRST, FIGURE_WORDS = 4 * FIGURE_KINDS /* four for each figure, in their order */ };
enum { SET_AUTO, SET_BELOW, SET_CENTERED, SET_BESIDE, SET_STACKED, SET_BEHIND };
enum { MOST_FIGURE_CARDS = 36, MOST_FIGURES_COVERED = 75 /* times the whole picture, by figures and their copies */ };

typedef struct {
	char id[ID_ROOM];
	int figure, ground, word;
	double x, y, width, height, reading, color_shift, turn, size, pace;
} FigureCard;

typedef struct {
	bool deals_cards; /* the style's own, as the seed has them: then `cards` aren't there */
	bool bends_word, shows_rules;
	int layout, word_place, word, word_font, frame, card_count;
	double mixed_figures, density, weight, lobe_count, hole, bend, swell, lean, accent_share, size, turn, word_size, letter_spacing, captions, text_size,
		gap, padding, mixed_grounds, copy_count, copy_turn, copy_scale, sliced, slice_count, wobble, stepped, twist, bulge;
	FigureCard cards[MOST_FIGURE_CARDS];
} Figures;

extern const FigureCard USUAL_FIGURE_CARD;
extern const char *const FIGURE_WORD_NAMES[WORD_FIRST + FIGURE_WORDS];

#endif
