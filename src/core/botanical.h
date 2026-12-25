#ifndef BOTANICAL_H
#define BOTANICAL_H
#include "basics.h"

/* What only Botanical goes by (BotanicalSchema in Linjal's schema.ts). */
enum BotanicalStyle { BOTANICAL_TRAILING, BOTANICAL_FOLIAGE, BOTANICAL_CLIMBING, BOTANICAL_SCATTERED, BOTANICAL_MEADOW, BOTANICAL_WREATH, BOTANICAL_BORDER, BOTANICAL_PRESSED };

typedef struct {
	double strength;
} Botanical;

#endif
