#include "kinds.h"
#include "own.h"

/* What a Growth is given: its settings, what a random throw makes, and its part of a link. */

#define FIELD(name, field, least, most) name, offsetof(Growth, field), least, most
#define SHARE(name, field, low, high) {FIELD(name, field, 0, 1), low, high, 1, 100, 1, false}

/* In the order that Linjal's schema has them in. */
static const Own OWN[] = {
	{FIELD("grown", grown, 0, 1), 0, 0, 1, 1, 0, false},
	SHARE("bedSize", bed_size, 45, 85),
	SHARE("fineBeds", fine_beds, 8, 60),
	SHARE("asideShare", aside_share, 30, 70),
	SHARE("slantShare", slant_share, 30, 80),
	SHARE("rodAmount", rod_amount, 8, 55),
	{FIELD("rodWidth", rod_width, 1, 12), 1, 3, 1, 1, 0.3, true},
	SHARE("calmShare", calm_share, 35, 80),
	SHARE("colorStray", color_stray, 30, 80),
	SHARE("bedStray", bed_stray, 20, 65),
	SHARE("flatness", flatness, 50, 100),
	SHARE("gradientHold", gradient_hold, 30, 65),
	{FIELD("gradientTilt", gradient_tilt, -75, 75), -30, 30, 1, 1, 0.4, false},
	{FIELD("shadeCount", shade_count, 2, MOST_SHADES), 6, 14, 1, 1, 0.25, true},
	SHARE("glintStrength", glint_strength, 10, 40),
	{FIELD("glintLength", glint_length, 6, 240), 40, 140, 1, 1, 1, false},
};
static const char PATH[] = "growth.";
static const OwnGroup OWN_GROWTH = {PATH, OWN, sizeof OWN / sizeof *OWN};
static const char *const FROM_NAMES[] = {"top", "bottom", "left", "right"};

Growth growth_default(void) {
	return (Growth){.grown = 1, .bed_size = 0.62, .fine_beds = 0.35, .aside_share = 0.5, .slant_share = 0.5, .rod_amount = 0.3, .rod_width = 1,
		.calm_share = 0.55, .color_stray = 0.5, .bed_stray = 0.4, .flatness = 0.75, .gradient_hold = 0.4, .shade_count = 40,
		.glint_strength = 0.25, .glint_length = 70};
}

void growth_throw(Pattern *p, uint32_t thrown) {
	Growth *g = &p->growth;
	throw_group(thrown, &OWN_GROWTH, g);
	g->grows_from = CHOICE(thrown, PATH, "growsFrom", FROM_TOP, FROM_TOP, FROM_TOP, FROM_BOTTOM, FROM_LEFT, FROM_RIGHT);
	g->is_mirrored = own_share(thrown, PATH, "isMirrored") < 0.18;
}

enum LinkRead growth_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	Growth *g = &p->growth;
	if (!member(top, "growth", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN_GROWTH, g) || !flag_of(&m, "isMirrored", &g->is_mirrored)) return LINK_NOT;
	return name_of(&m, "growsFrom", FROM_NAMES, 4, &g->grows_from);
}

void growth_put(Writer *w, const Pattern *p) {
	const Growth *g = &p->growth;
	put(w, ",\"growth\":{\"growsFrom\":\"%s\",\"isMirrored\":%s", FROM_NAMES[g->grows_from], g->is_mirrored ? "true" : "false");
	put_own(w, &OWN_GROWTH, g, ",");
	put(w, "}");
}
