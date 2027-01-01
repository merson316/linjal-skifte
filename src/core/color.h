#ifndef COLOR_H
#define COLOR_H
#include "pattern.h"

/* Mixing and shading in OKLab, where both look even to the eye. */

typedef struct {
	double l, a, b; /* how light, and how far to red over green and to yellow over blue */
} Lab;
Lab color_lab(Rgba color);
Rgba color_of_lab(Lab lab, double alpha); /* `alpha` to 255; what a screen can't show is cut off */
Rgba color_shown(Lab lab);                /* no stronger than its lightness and hue can be shown */

Rgba color_hsv(double h, double s, double v); /* hue in degrees, the rest 0 to 1 */
Rgba color_mix(Rgba from, Rgba to, double t);
Rgba color_shade(Rgba color, double amount); /* -1 darkest to 1 lightest, same hue */
double color_lightness(Rgba color); /* 0 to 1 */
Rgba contrast_on(Rgba color);       /* black or white, whichever reads on it */
Rgba color_ramp(const Rgba *colors, int count, double share);

#endif
