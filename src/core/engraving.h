#ifndef ENGRAVING_H
#define ENGRAVING_H
#include "basics.h"

/* What only an Engraving goes by (EngravingSchema in Linjal's schema.ts). */
enum EngravingStyle { ENGRAVING_SPHERES, ENGRAVING_DRAPERY, ENGRAVING_SHELLS, ENGRAVING_KNOTS, ENGRAVING_RINGS, ENGRAVING_CLOUDS, ENGRAVING_SEA };

typedef struct {
	double strength;
} Engraving;

#endif
