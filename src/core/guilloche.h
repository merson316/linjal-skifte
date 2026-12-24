#ifndef GUILLOCHE_H
#define GUILLOCHE_H
#include "basics.h"

/* What only a Guilloche goes by (GuillocheSchema in Linjal's schema.ts): its parts, each of them rings or strips
 * of fine lines. A style's design makes a part's rings from a few settings; only links can say them one by one. */
enum GuillocheStyle { GUILLOCHE_BANKNOTE, GUILLOCHE_MEDALLION, GUILLOCHE_CERTIFICATE, GUILLOCHE_DIAL, GUILLOCHE_WAVES, GUILLOCHE_LACE, GUILLOCHE_FRIEZES, GUILLOCHE_CORONA };

/* In the order they're in links. */
enum { FIELDS, RIBBONS, ROSETTES, BORDERS, PART_SORTS };
enum { MOST_FIELDS = 6, MOST_RIBBONS = 16, MOST_ROSETTES = 24, MOST_BORDERS = 6,
	MOST_PARTS = MOST_FIELDS + MOST_RIBBONS + MOST_ROSETTES + MOST_BORDERS };
enum { ROSETTE_LACE, ROSETTE_PETALS, ROSETTE_STAR, ROSETTE_BLOOM, ROSETTE_LOOPS, ROSETTE_WHEEL, DESIGNS };
enum { BAND_BRAID, BAND_SCALLOPS, BAND_CHAIN, BAND_LACE, BAND_LOOPS, BAND_GRAIN };
enum { FIELD_SILK, FIELD_WAVES, FIELD_MOIRE, FIELD_NET, FIELD_GRAIN, FIELD_BASKET };
enum { INKS_STRANDS, INKS_RINGS, INKS_OUTWARD, INKS_ACROSS, INKINGS };
enum { WEAVE_STRANDS, WEAVE_COURSES, WEAVE_RAYS, WEAVINGS };

/* What a part has of its own sort, by its place in `own`. */
enum { ROSETTE_X, ROSETTE_Y, ROSETTE_SIZE, ROSETTE_STRETCH, ROSETTE_TURN, ROSETTE_COUNT, ROSETTE_DEPTH, ROSETTE_HOLE, PART_OWN };
enum { BAND_WIDTH, WAVE_LENGTH, BORDER_INSET, BORDER_ROUNDNESS }; /* a ribbon has the first two */
enum { FIELD_ANGLE, FIELD_DEPTH = WAVE_LENGTH + 1 };              /* and between them its waves' length too */

/* Things one after another in one of the lists of a Laces. */
typedef struct {
	uint16_t first;
	uint8_t count;
} Span16;

typedef struct {
	double count, depth, shift, tip;
} EdgeWave;
typedef struct {
	uint8_t kind;
	Span16 inks;
	double wave_count, depth, step, run, density, loop, shift, line_scale;
} LineWeave;
typedef struct {
	double at[2], pace; /* its inner and its outer edge */
	Span16 waves[2], weaves, inks;
} LineRing;

/* What parts have different numbers of, each sort all together, so a pattern has no room for lists that are
 * nearly always empty: a tone takes one number, a place two and a wave four. */
enum { MOST_LACE_NUMBERS = 1100, MOST_LACE_WEAVES = 32, MOST_LACE_RINGS = 24 };
typedef struct {
	int number_count, weave_count, ring_count;
	double numbers[MOST_LACE_NUMBERS];
	LineWeave weaves[MOST_LACE_WEAVES];
	LineRing rings[MOST_LACE_RINGS];
} Laces;

typedef struct {
	char id[ID_ROOM];
	uint8_t design, coloring;
	bool is_backed, is_placed;
	bool is_behind; /* of a rosette: under the rest; of a border: the ground covers what's outside it */
	Span16 inks, points, rings;
	double density, loop, line_scale, strength, own[PART_OWN];
} LacePart;

typedef struct {
	char id[ID_ROOM];
	double strength, width, angle, place;
} LaceShine;

typedef struct {
	double swell, relief;
	int shine_count;
	uint8_t counts[PART_SORTS]; /* of the parts, which are one sort after another */
	LaceShine shines[MOST_LOTS];
	LacePart parts[MOST_PARTS];
	Laces laces;
} Guilloche;

#endif
