#include "color.h"

#include <math.h>

#include "num.h"

static double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }

static uint8_t byte_of(double x) { return (uint8_t)js_round(clamp(x, 0, 255)); }

static double to_linear(uint8_t channel) {
	double c = channel / 255.0;
	return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double from_linear(double c) {
	return (c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1 / 2.4) - 0.055) * 255;
}

Lab color_lab(Rgba c) {
	double r = to_linear(c.r), g = to_linear(c.g), b = to_linear(c.b);
	double l = cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b);
	double m = cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b);
	double s = cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
	return (Lab){0.2104542553 * l + 0.793617785 * m - 0.0040720468 * s,
		1.9779984951 * l - 2.428592205 * m + 0.4505937099 * s,
		0.0259040371 * l + 0.7827717662 * m - 0.808675766 * s};
}

static void linear_of(Lab c, double rgb[3]) {
	double l = c.l + 0.3963377774 * c.a + 0.2158037573 * c.b;
	double m = c.l - 0.1055613458 * c.a - 0.0638541728 * c.b;
	double s = c.l - 0.0894841775 * c.a - 1.291485548 * c.b;
	l *= l * l;
	m *= m * m;
	s *= s * s;
	rgb[0] = 4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s;
	rgb[1] = -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s;
	rgb[2] = -0.0041960863 * l - 0.7034186147 * m + 1.707614701 * s;
}

Rgba color_of_lab(Lab c, double alpha) {
	double rgb[3];
	linear_of(c, rgb);
	return (Rgba){byte_of(from_linear(rgb[0])), byte_of(from_linear(rgb[1])), byte_of(from_linear(rgb[2])), byte_of(alpha)};
}

Rgba color_shown(Lab c) {
	double light = clamp(c.l, 0, 1), chroma = hypot(c.a, c.b), low = 0, high = 0.4;
	if (chroma == 0) return color_of_lab((Lab){light, 0, 0}, 255);
	/* The strongest that all three channels still have room for. */
	for (int step = 0; step < 14; step++) {
		double middle = (low + high) / 2, rgb[3];
		bool shown = true;
		linear_of((Lab){light, c.a / chroma * middle, c.b / chroma * middle}, rgb);
		for (int i = 0; i < 3; i++) shown &= rgb[i] >= -0.00002 && rgb[i] <= 1.0002;
		if (shown) low = middle;
		else high = middle;
	}
	double by = fmin(low / chroma, 1);
	return color_of_lab((Lab){light, c.a * by, c.b * by}, 255);
}

static double lerp(double a, double b, double t) { return a + (b - a) * t; }

Rgba color_hsv(double h, double s, double v) {
	double turn = fmod(fmod(h, 360) + 360, 360) / 60;
	double c = v * s, x = c * (1 - fabs(fmod(turn, 2) - 1)), m = v - c;
	const double parts[6][3] = {{c, x, 0}, {x, c, 0}, {0, c, x}, {0, x, c}, {x, 0, c}, {c, 0, x}};
	const double *p = parts[(int)turn % 6];
	return (Rgba){byte_of((p[0] + m) * 255), byte_of((p[1] + m) * 255), byte_of((p[2] + m) * 255),
		255};
}

Rgba color_mix(Rgba from, Rgba to, double t) {
	Lab a = color_lab(from), b = color_lab(to);
	return color_of_lab((Lab){lerp(a.l, b.l, t), lerp(a.a, b.a, t), lerp(a.b, b.b, t)},
		lerp(from.a, to.a, t));
}

Rgba color_shade(Rgba color, double amount) {
	Lab c = color_lab(color);
	/* Darker shades lose a little colour and lighter ones keep it, as a lit facet does. */
	double chroma = amount < 0 ? 1 + amount * 0.35 : 1 - amount * 0.25;
	return color_of_lab((Lab){clamp(c.l + amount, 0, 1), c.a * chroma, c.b * chroma}, color.a);
}

double color_lightness(Rgba color) { return color_lab(color).l; }

Rgba color_ramp(const Rgba *colors, int count, double share) {
	if (count == 1) return colors[0];
	double at = clamp(share, 0, 1) * (count - 1);
	int from = (int)fmin(floor(at), count - 2);
	return color_mix(colors[from], colors[from + 1], at - from);
}

Rgba contrast_on(Rgba color) { return color_lightness(color) > 0.62 ? (Rgba){0, 0, 0, 255} : (Rgba){255, 255, 255, 255}; }
