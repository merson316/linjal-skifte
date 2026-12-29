#ifndef FLUX_H
#define FLUX_H
#include "basics.h"

/* What only Flux goes by (FluxSchema in Linjal's flux/fluxSchema.ts). */
enum FluxPartKind { FLUX_SWEEP, FLUX_RINGS, FLUX_BEAM, FLUX_SLAB, FLUX_CURTAIN, FLUX_STRINGS, FLUX_KNOT, FLUX_SIGNAL, FLUX_MAGNET, FLUX_ORBIT, FLUX_LOOPS,
	FLUX_GLOBE, FLUX_STREAKS, FLUX_KINDS };
enum FluxStyle { FLUX_FLARE, FLUX_ECLIPSE, FLUX_WHIRLPOOL, FLUX_CURTAINS, FLUX_NET, FLUX_FOUNTAIN, FLUX_STRUNG, FLUX_KNOTTED, FLUX_MEETING, FLUX_LANTERN,
	FLUX_BROKEN, FLUX_MAGNETS, FLUX_HALO, FLUX_WORLD, FLUX_WARP };
enum { MOST_FLUX_PARTS = 16 };

typedef struct {
	char id[ID_ROOM];
	int kind;
	double x, y, size, angle, spread, bend, lines, strength, color_number, end_color_number, hollow, turns, uneven, seen_from, seen_to;
} FluxPart;

typedef struct {
	bool deals_parts; /* the seed puts them in: then `parts` aren't there */
	int part_count;
	double power, burn, bloom, thickness, wear, wear_length, ghost_strength, ghost_count, ghost_shift, ghost_angle, washed, slip, slip_count, twist,
		wind_strength, wind_roughness, dust;
	FluxPart parts[MOST_FLUX_PARTS];
} Flux;

extern const FluxPart USUAL_FLUX_PART;

#endif
