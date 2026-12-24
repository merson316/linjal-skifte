#ifndef PIXELLAND_H
#define PIXELLAND_H
#include "basics.h"

/* What only a Pixel land goes by (PixelLandSchema in Linjal's schema.ts). */
enum PixelStyle { PIXEL_LAKE, PIXEL_ISLANDS, PIXEL_DESERT, PIXEL_FOREST, PIXEL_CITY, PIXEL_ALPINE, PIXEL_SHORE };

typedef struct {
	double hour;
} PixelLand;

#endif
