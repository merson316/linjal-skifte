#ifndef CIRCUIT_H
#define CIRCUIT_H
#include "turing.h"

/* What only Circuit board goes by (CircuitBoardSchema in Linjal's schema.ts). */
enum { BOARD_SCATTERED, BOARD_PROCESSOR, BOARD_ROUND, BOARD_MODULES, BOARD_TRACES, BOARD_BUS, BOARD_RIBBON, BOARD_VORTEX, BOARD_WINDINGS, BOARD_STREETS,
	BOARD_HONEY, BOARD_CALM, BOARD_STYLES };
enum { WAYS_AUTO, WAYS_EIGHTHS, WAYS_SQUARE, WAYS_HEX };
enum { TRACED_SOLID, TRACED_HOLLOW, TRACED_DASHED, TRACED_DOTTED };
enum { TRACED_IN_ONE, TRACED_BY_BUNDLE, TRACED_ACROSS, TRACED_BY_LENGTH };
enum { PAD_RINGS, PAD_DOTS, PAD_SQUARES };
enum { CHIP_SQUARE, CHIP_ROUND, CHIP_STRIP, CHIP_HOLE, CHIP_BARE };
enum { MOST_CIRCUIT_PARTS = 24 };

typedef struct {
	char id[ID_ROOM];
	int kind;
	double x, y, size, stretch;
} CircuitPart;

typedef struct {
	int corners, drawn_as, coloring, pads, mirror, part_count; /* the mirror is one of Turing's */
	double fullness, trace_length, straightness, togetherness, windings, corner_rounding, trace_width, width_variation, accent_share, pad_size, chip_size,
		chip_detail, part_share, via_share, drawn, light_share, light_length, light_rounds, glow, relief, melt, bulge;
	CircuitPart parts[MOST_CIRCUIT_PARTS];
} Circuit;

#endif
