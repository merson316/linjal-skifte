#ifndef OPART_H
#define OPART_H
#include "basics.h"

/* What only Op art goes by (OpArtSchema in Linjal's schema.ts): where its figure is bent, and what it's
 * inked in. A seed gives up to three warps or tunnels, and one light. */
enum OpArtStyle { OP_CHECKS, OP_STRIPES, OP_DOTS, OP_CUBES, OP_TUNNEL };
enum WarpKind { WARP_BULGE, WARP_TWIRL, WARP_ROLL, WARP_WAVE };

typedef struct {
	char id[ID_ROOM];
	enum WarpKind kind;
	double x, y, size, strength, rim, angle, wave_count, wave_shift, accent_strength, tone;
	bool is_placed; /* by someone: only Linjal's throws go by it */
} OpWarp;           /* a place where it swells, turns or waves, or below 0 the other way */
#define MOST_WARPS 12

typedef struct {
	char id[ID_ROOM];
	double x, y, twist, accent_strength, tone;
	bool is_placed;
} OpTunnel; /* where one ends, far off */
#define MOST_TUNNELS 6

typedef struct {
	char id[ID_ROOM];
	double angle, strength;
} OpLight;

typedef struct {
	double overall_strength, ink_share;
	bool inks_in_turn; /* in each colour but the first, or all in the second */
	int warp_count, tunnel_count, light_count;
	OpWarp warps[MOST_WARPS];
	OpTunnel tunnels[MOST_TUNNELS];
	OpLight lights[MOST_LOTS];
} OpArt;

#endif
