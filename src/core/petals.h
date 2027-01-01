#ifndef PETALS_H
#define PETALS_H
#include "basics.h"

/* What only Petals goes by (PetalsSchema in Linjal's petals/petalsSchema.ts). */
enum PetalStyle { PETALS_DAHLIA, PETALS_LOTUS, PETALS_PINECONE, PETALS_SUNFLOWER, PETALS_QUILLS, PETALS_BEADS, PETALS_MOSAIC, PETAL_STYLES };
enum PetalColors { PETALS_OUTWARD, PETALS_SPIRALS, PETALS_AROUND, PETAL_COLORINGS };
enum { MOST_BLOOMS = 24 };

/* A middle that petals grow round. */
typedef struct {
	char id[ID_ROOM];
	double x, y, size, color_shift;
} PetalBloom;

typedef struct {
	int bloom_count, colors_by;
	double turn_between, growth, length, width, curl, bud, open_middle, tide, tide_count, depth, crease, light, light_angle, arm_count, color_rounds;
	PetalBloom blooms[MOST_BLOOMS];
} Petals;

#endif
