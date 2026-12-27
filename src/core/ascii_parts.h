#ifndef ASCII_PARTS_H
#define ASCII_PARTS_H
#include "scene_parts.h"

/* A scene to type: how bright it is at a place, from its middle, 1 being half the picture's shorter side. */

/* What a place looks like: from 0, nothing there, to 1, and whether it's of the scene's second thing, as a planet's ring is. */
typedef struct {
	double tone;
	bool is_second;
} Seen;

/* How wide and tall a character is in the scene's own measure, and how far down from its middle the picture goes. */
typedef struct {
	double wide, tall, reach;
} TypedGrid;

/* Noise that comes round again after so many steps each way. */
typedef struct {
	int across, around;
	const float *values;
} Loop;

enum { ASCII_LOOPS = 10, ASCII_THROWS = 105 };

typedef struct {
	int scene;
	double seed, flow;
	double v[ASCII_THROWS]; /* what the scene threw, in its order, and what goes for all its places */
	Loop loops[ASCII_LOOPS];
	Noise noises[2];
} View;

View *view_make(Arena *arena, int scene, double seed, double flow);
Seen view_at(const View *view, double x, double y, const TypedGrid *grid);

static inline double between(double value, double least, double most) { return fmin(fmax(value, least), most); }
static inline double part_way(double a, double b, double t) { return a + (b - a) * t; }
/* What's left over, never below 0. */
static inline double left_of(double value, double by) { return fmod(fmod(value, by) + by, by); }

#endif
