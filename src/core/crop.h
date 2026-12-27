#ifndef CROP_H
#define CROP_H
#include "scene.h"

/* Which part of a pattern shows, as only a link says it (patternCrop.ts in Linjal). */
bool crop_is_whole(const Crop *crop);

/* From a place in the pattern as it's made to where it's seen. */
typedef struct {
	bool crops;
	double zoom;
	Vec turned; /* what a step across has become */
	Vec from;   /* where the corner is seen */
} Cropping;
/* It always covers the picture: turned, it's as near as that needs. */
Cropping cropping_of(const Crop *crop, double w, double h);

static inline Vec place_seen(const Cropping *to, Vec at) {
	return (Vec){to->from.x + at.x * to->turned.x - at.y * to->turned.y, to->from.y + at.x * to->turned.y + at.y * to->turned.x};
}

/* The colours that an item takes along an angle over the whole picture, as a paint of its own. */
Paint paint_of_ramp(Arena *arena, const Item *item, double w, double h);

/* All of a finished scene brought nearer, turned and moved. What it held is left as it was. */
void crop_scene(Arena *arena, const Cropping *to, Scene *scene);

#endif
