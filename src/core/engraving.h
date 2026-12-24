#ifndef ENGRAVING_H
#define ENGRAVING_H
#include "basics.h"

/* What only an Engraving goes by (EngravingSchema in Linjal's schema.ts): what's in the picture, the light on it, and
 * how its lines are cut. */
enum EngravingStyle { ENGRAVING_SPHERES, ENGRAVING_DRAPERY, ENGRAVING_SHELLS, ENGRAVING_KNOTS, ENGRAVING_RINGS, ENGRAVING_CLOUDS,
	ENGRAVING_SEA, ENGRAVING_STYLES };
enum EngravedThing { ENGRAVED_BALL, ENGRAVED_RING, ENGRAVED_SHELL, ENGRAVED_KNOT, ENGRAVED_CLOUD, ENGRAVED_THINGS };

typedef struct {
	char id[ID_ROOM];
	enum EngravedThing kind;
	bool is_placed;
	double x, y, size, turn, tilt;
	double links, flatness; /* of a chain of rings, and of a cloud */
	double darkness, tone;
} EngravedForm;
typedef struct {
	char id[ID_ROOM];
	bool is_placed;
	double x, y, height, strength, ray_strength;
} EngravedLight;
typedef struct {
	char id[ID_ROOM];
	bool is_placed;
	double angle, spacing, weight, starts_at, tone, shift_x, shift_y;
} EngravedHatch; /* one laying of lines: the first carries the form, the rest cross it in the dark */
typedef struct {
	char id[ID_ROOM];
	bool is_placed;
	double angle, size, depth, wander;
} EngravedFold; /* across the cloth, or a swell over the sea */

#define MOST_ENGRAVED 16
typedef struct {
	int form_count, light_count, hatch_count, fold_count;
	EngravedForm forms[MOST_ENGRAVED];
	EngravedLight lights[MOST_LOTS];
	EngravedHatch hatches[MOST_LOTS];
	EngravedFold folds[MOST_LOTS];
	double bend, line_strength, contrast, brightness, shadow_strength, outline_strength, flicks, hand_strength, horizon;
} Engraving;

#endif
