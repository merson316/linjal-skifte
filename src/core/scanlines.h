#ifndef SCANLINES_H
#define SCANLINES_H
#include "basics.h"

/* What only Scanlines goes by (ScanlinesSchema in Linjal's schema.ts): what's on the screen, and the strokes of light
 * it's drawn with. */
enum ScanlinesStyle { SCANLINES_CLOSEUP, SCANLINES_DOTS, SCANLINES_WIREFRAME, SCANLINES_SLOT, SCANLINES_ROLLING, SCANLINES_TORN };
enum Shown { SHOWN_SUN, SHOWN_MOON, SHOWN_BALL, SHOWN_RING, SHOWN_GLOBE, SHOWN_CROSS, SHOWN_POLYGON, SHOWN_STAR, SHOWN_HEART,
	SHOWN_LETTER, SHOWN_SPIRAL, SHOWN_TUNNEL, SHOWN_BOXES, SHOWN_FLOOR, SHOWN_HILLS, SHOWN_TRACE, SHOWN_WAVES, SHOWN_RAMP,
	SHOWN_BARS, SHOWN_SLASHES, SHOWN_STARS, SHOWN_CLOCK, SHOWN_GRID, SHOWN_COUNT };

#define MOST_SHOWN 24
#define MOST_OF_SCREEN 8 /* of every other list, and of the inks of a picture */
typedef struct {
	char id[ID_ROOM];
	bool has_color, adds_light;
	char letter;
	uint8_t ink_count, inks[MOST_OF_SCREEN]; /* which of the pattern's colours light it, 1 the first after the ground; none is all */
	Rgba color;
	enum Shown kind;
	double x, y, size, stretch, angle, count, thickness, strength, fade, hour, minute, pace;
} ScreenPicture;
typedef struct {
	char id[ID_ROOM];
	bool has_color; /* or it's the pattern's own in its place */
	Rgba color;
	double x, width, drop, strength;
} ScreenStroke;
typedef struct {
	char id[ID_ROOM];
	bool is_placed;
	double y, height, strength, pace;
} ScreenBand;
typedef struct {
	char id[ID_ROOM];
	bool is_placed;
	double y, height, slide, tear, lost_stroke, pace;
} ScreenFault;
typedef struct {
	char id[ID_ROOM];
	bool is_placed;
	double x, y, lag, strength;
} ScreenGhost;

typedef struct {
	bool deals_pictures; /* the seed puts them on, and these aren't shown */
	bool is_over;        /* one stroke of a cell hangs out under another, rather than all side by side */
	int picture_count, stroke_count, band_count, fault_count, ghost_count;
	ScreenPicture pictures[MOST_SHOWN];
	ScreenStroke strokes[MOST_OF_SCREEN];
	ScreenBand bands[MOST_OF_SCREEN];
	ScreenFault faults[MOST_OF_SCREEN];
	ScreenGhost ghosts[MOST_OF_SCREEN];
	double cell_width, stagger, fringe_drop, stroke_width, stroke_length, swell, tip_fade, heat, halo, screen_glow, brightness,
		contrast, pixel_width, dither_strength, softness, light_steps, bulge, edge_fade, noise_strength, flicker_strength,
		roll_shift, fault_shift, flicker_shift;
} Scanlines;

#endif
