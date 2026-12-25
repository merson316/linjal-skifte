#ifndef SCANLINES_H
#define SCANLINES_H
#include "basics.h"

/* What only Scanlines goes by (ScanlinesSchema in Linjal's schema.ts). */
enum ScanlinesStyle { SCANLINES_CLOSEUP, SCANLINES_DOTS, SCANLINES_WIREFRAME, SCANLINES_SLOT, SCANLINES_ROLLING, SCANLINES_TORN };

typedef struct {
	double strength;
} Scanlines;

#endif
