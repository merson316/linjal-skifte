#ifndef ONELINE_H
#define ONELINE_H
#include "basics.h"

/* What only One line goes by (OneLineSchema in Linjal's schema.ts). Shapes and companions are only
 * there if there's something in their list; the others have one of each from a seed, and more only in links. */
enum { V_FOLDED, V_WANDER, V_SWITCHBACK, V_KEYS, V_COILED }; /* its styles, as ways to go over the picture */
enum LineShape { SHAPE_HEART, SHAPE_STAR, SHAPE_BALL, SHAPE_DISC, SHAPE_RING, SHAPE_MOON, SHAPE_BAND, SHAPE_HILLS, LINE_SHAPES };
enum Beside { BESIDE_INLINE, BESIDE_CASING, BESIDE_SHADOW, BESIDE_TRACK, BESIDES };
enum Along { ALONG_LENGTH, ALONG_BANDS, ALONG_PLACE, ALONG_FOCUS, ALONG_SINGLE, ALONGS };
enum DotAt { DOT_BOTH, DOT_START, DOT_END, DOTS_AT };

typedef struct {
	char id[ID_ROOM];
	enum LineShape shape;
	bool is_placed;
	double x, y, size, turn, softness, detail, pull, swell;
} LineFocus; /* a shape in the picture, in which the line runs finer, thicker or closer */
typedef struct {
	char id[ID_ROOM];
	enum Beside style;
	bool is_placed;
	double width, strength;
} LineCompanion; /* a line that goes with it all the way */
typedef struct {
	char id[ID_ROOM];
	double strength, count, length, speed;
} LinePulse;
typedef struct {
	char id[ID_ROOM];
	double strength, scale;
} LineSway;
typedef struct {
	char id[ID_ROOM];
	double strength, spacing;
} LineSwell;
typedef struct {
	char id[ID_ROOM];
	double strength, reach;
} LineGlow;
typedef struct {
	char id[ID_ROOM];
	enum DotAt at;
	double size;
} LineEndDot;

#define MOST_PULSES 6
#define MOST_FOCUSES 6
#define MOST_OF_LINE 4 /* sways, swells, glows, dots and companions */
typedef struct {
	double thickness, roundness, zigzag, inset, even_width, nib, color_runs, drawn_share, draw_shift;
	bool runs_down;
	enum Along coloring;
	int pulse_count, sway_count, swell_count, glow_count, dot_count, focus_count, companion_count;
	LinePulse pulses[MOST_PULSES];
	LineSway sways[MOST_OF_LINE];
	LineSwell swells[MOST_OF_LINE];
	LineGlow glows[MOST_OF_LINE];
	LineEndDot dots[MOST_OF_LINE];
	LineFocus focuses[MOST_FOCUSES];
	LineCompanion companions[MOST_OF_LINE];
} OneLine;

#endif
