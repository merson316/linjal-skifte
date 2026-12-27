#ifndef OWN_H
#define OWN_H
#include <stddef.h>

#include "num.h"
#include "pattern.h"

/* The settings that only one kind goes by, as a list: what Linjal calls each, where it's kept, what
 * it can be, and what a random throw gives it. Throws and links are both made from it. */
typedef struct {
	const char *name;
	size_t offset; /* of a double */
	double least, most;
	double low, high, step, by; /* thrown between, in what Linjal's page shows: `by` times the setting */
	double often;               /* how often it's thrown at all */
	bool whole;
} Own;

typedef struct {
	const char *path; /* before the names */
	const Own *own;
	int count;
} OwnGroup;

extern const OwnGroup OWN_HEAT, OWN_HEAT_PULSE, OWN_GROUND, OWN_SPECKS, OWN_POINT, OWN_CONNECTION, OWN_DITHER,
	OWN_INDUSTRIAL, OWN_HERO, OWN_GUIDE;
extern const char *const GROUND_NAMES[4], *const ROUTE_NAMES[4], *const METHOD_NAMES[9], *const COMPOSITION_NAMES[COMPOSITIONS],
	*const ICON_SET_NAMES[4], *const ICON_STYLE_NAMES[4], *const CORNERS_NAMES[3], *const SUBJECT_NAMES[6], *const GUIDES_NAMES[5];

static inline double *own_at(void *held, const Own *own) { return (double *)((char *)held + own->offset); }

Heat heat_default(void);
Dither dither_default(void);
HeatGround ground_default(void);
HeatSpecks specks_default(void);
Hotspot hotspot_default(void);
HeatConnection connection_default(void);
Industrial industrial_default(void);
Hero hero_default(void);
Guide guide_default(void);

/* Throws the settings of the pattern's own kind, if it has any, and what goes with them. `in_set` leaves
 * it the colours it has, where the kind may have some of its own. */
void own_default(Pattern *pattern);
void own_throw(Pattern *pattern, Rng *rng, bool in_set);

/* The parts of a throw, for the kinds that are in files of their own. `thrown` goes with the path and
 * the name of a setting: what's thrown for it, from 0 to 1. */
double own_share(uint32_t thrown, const char *path, const char *name);
void throw_group(uint32_t thrown, const OwnGroup *group, void *held);
int pick_by(double share, int count);
/* Gives a pattern colours that its kind has for itself, which end at a 0. */
void wear_own(Pattern *pattern, const uint32_t *colors);
/* One of a list of names, some of them there more than once to come oftener. */
#define CHOICE(thrown, path, name, ...) ((const uint8_t[]){__VA_ARGS__})[ \
	pick_by(own_share(thrown, path, name), (int)sizeof((const uint8_t[]){__VA_ARGS__}))]

/* Which throw one of a list has, by its id, so that taking another away leaves it as it was. */
int own_place(const char *id);

/* A number from text, as Linjal makes seeds from words. */
uint32_t seed_of_text(const char *before, const char *text, uint32_t most);

#endif
