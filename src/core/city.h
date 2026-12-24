#ifndef CITY_H
#define CITY_H
#include "basics.h"

/* What only an Isometric city goes by (CitySchema in Linjal's schema.ts). */
enum CityStyle { CITY_METROPOLIS, CITY_BLOCKS, CITY_OLD_TOWN };

typedef struct {
	double fullness;
} City;

#endif
