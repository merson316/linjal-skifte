#ifndef GUILLOCHE_H
#define GUILLOCHE_H
#include "basics.h"

/* What only a Guilloche goes by (GuillocheSchema in Linjal's schema.ts). */
enum GuillocheStyle { GUILLOCHE_BANKNOTE, GUILLOCHE_MEDALLION, GUILLOCHE_CERTIFICATE, GUILLOCHE_DIAL, GUILLOCHE_WAVES, GUILLOCHE_LACE, GUILLOCHE_FRIEZES, GUILLOCHE_CORONA };

typedef struct {
	double strength;
} Guilloche;

#endif
