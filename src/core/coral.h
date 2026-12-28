#ifndef CORAL_H
#define CORAL_H
#include "turing.h"

/* What only Coral goes by (CoralSchema in Linjal's schema.ts). */
enum { CORAL_PLAIN, CORAL_BRAIN, CORAL_COLONY, CORAL_SNOWFLAKE, CORAL_POLYPS, CORAL_AGES, CORAL_RING, CORAL_HEART, CORAL_REEF, CORAL_RIPPLES, CORAL_FRAME,
	CORAL_BEADS, CORAL_SMALL, CORAL_STYLES };
enum { FROM_AUTO, FROM_CIRCLE, FROM_RING, FROM_SQUARE, FROM_TRIANGLE, FROM_STAR, FROM_HEART, FROM_BAR, FROM_FRAME };
enum { CORAL_PIECE_STONE = 7 }; /* those before it are what it starts from, less one */
enum { GROWS_AUTO, GROWS_ANYWHERE, GROWS_AT_TIPS, GROWS_OUTSIDE, GROWS_IN_PATCHES, GROWS_ALONG };
enum { CORAL_FILLED, CORAL_LINES, CORAL_DOTS };
enum { CORAL_TINTED_AUTO, CORAL_TINTED_ACROSS, CORAL_TINTED_OUTWARD, CORAL_TINTED_EACH, CORAL_TINTED_ONE };
enum { MOST_CORAL_PIECES = 16 };

typedef struct {
	char id[ID_ROOM];
	int kind;
	double x, y, size, turn;
} CoralPiece;

typedef struct {
	int starts_from, grows_at, drawn_as, coloring, mirror, piece_count; /* the mirror is one of Turing's */
	double grown, reach, start_size, crowding, growth_bias, stiffness, boxiness, twist, current, current_size, symmetry, inset, fatness, layer_count,
		layer_gap, bristle_length, bristle_spacing, bristle_width, relief, ripple, ripple_length, sway;
	CoralPiece pieces[MOST_CORAL_PIECES];
} Coral;

#endif
