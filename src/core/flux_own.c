#include "flux_parts.h"
#include "kinds.h"
#include "own.h"

/* What Flux is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high, often) {name, offsetof(HELD, field), least, most, low, high, 1, 100, often, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "flux.";

#define HELD Flux
static const Own LIGHT[] = {
	THROWN("power", power, 0, 2, 85, 150, 1),
	THROWN("burn", burn, 0, 1, 30, 100, 1),
	THROWN("bloom", bloom, 0, 2, 30, 130, 1),
	THROWN("thickness", thickness, 0.3, 8, 80, 160, 1),
	THROWN("wear", wear, 0, 1, 30, 90, 1),
	THROWN("wearLength", wear_length, 0.1, 8, 50, 250, 1),
	THROWN("ghostStrength", ghost_strength, 0, 1.5, 0, 100, 1),
	WHOLE("ghostCount", ghost_count, 1, 6),
	PLAIN("ghostShift", ghost_shift, 0, 0.3),
	{"ghostAngle", offsetof(Flux, ghost_angle), -360, 360, -180, 180, 1, 1, 1, false},
	THROWN("washed", washed, 0, 1, 10, 70, 1),
	THROWN("slip", slip, 0, 1, 10, 50, 0.2),
	{"slipCount", offsetof(Flux, slip_count), 2, 60, 4, 24, 1, 1, 1, true},
	{"twist", offsetof(Flux, twist), -3, 3, -1.6, 1.6, 0.05, 1, 0.2, false},
	THROWN("windStrength", wind_strength, 0, 1, 15, 60, 0.35),
	THROWN("windRoughness", wind_roughness, 0, 3, 0, 200, 1),
	THROWN("dust", dust, 0, 1, 0, 80, 1),
};
#undef HELD
#define HELD FluxPart
static const Own PART[] = {
	PLAIN("x", x, -2, 3),
	PLAIN("y", y, -2, 3),
	PLAIN("size", size, 0.02, 4),
	PLAIN("angle", angle, -360, 360),
	PLAIN("spread", spread, 1, 360),
	PLAIN("bend", bend, -720, 720),
	WHOLE("lines", lines, 1, 2000),
	PLAIN("strength", strength, 0, 3),
	WHOLE("colorNumber", color_number, 1, 64),
	WHOLE("endColorNumber", end_color_number, 1, 64),
	PLAIN("hollow", hollow, 0, 1),
	PLAIN("turns", turns, 0, 40),
	PLAIN("uneven", uneven, 0, 1),
	PLAIN("seenFrom", seen_from, 0, 1),
	PLAIN("seenTo", seen_to, 0, 1),
};
#undef HELD
static const OwnGroup OWN = GROUP(LIGHT);
static const char *const PART_NAMES[] = {"sweep", "rings", "beam", "slab", "curtain", "strings", "knot", "signal", "magnet", "orbit", "loops", "globe", "streaks"};
static const OwnList PARTS = {"parts", offsetof(Flux, parts), offsetof(Flux, part_count), sizeof(FluxPart), MOST_FLUX_PARTS, &USUAL_FLUX_PART, GROUP(PART),
	"kind", offsetof(FluxPart, kind), PART_NAMES, FLUX_KINDS, 0, NULL};

const FluxPart USUAL_FLUX_PART = {.x = 0.5, .y = 0.5, .size = 0.8, .spread = 60, .lines = 120, .strength = 1, .color_number = 2, .end_color_number = 3,
	.turns = 3, .uneven = 0.4, .seen_to = 1};

Flux flux_default(void) {
	return (Flux){.deals_parts = true, .power = 1, .burn = 0.5, .bloom = 0.8, .thickness = 1, .wear = 0.6, .wear_length = 1, .ghost_strength = 0.5,
		.ghost_count = 1, .ghost_shift = 0.008, .ghost_angle = 20, .washed = 0.4, .slip_count = 9, .wind_roughness = 0.6, .dust = 0.3};
}

static const uint32_t OWN_SETS[10][5] = {
	{0x0b0a09, 0xe6e0c0, 0xe4541a, 0x9fc4b4}, /* Burnt orange */
	{0x04070c, 0xdfe9e4, 0xe8702a, 0x2f6fe8}, /* Deep signal */
	{0x0c0a08, 0xefe3b0, 0xd9781c, 0x5f86c8}, /* Old amber */
	{0x07100f, 0xe9f2df, 0x2fa59a, 0xe2603a}, /* Tide pool */
	{0x0a0712, 0xf3e6ff, 0xa24bff, 0xff6a5c}, /* Violet hour */
	{0x030906, 0xe4ffd9, 0x3fdc6a, 0x1f8f7a}, /* Phosphor */
	{0x0d0305, 0xffe4d6, 0xff2d2d, 0xa3143a}, /* Red room */
	{0x07090d, 0xffffff, 0x8fa3bd, 0x4a5a74}, /* Moonlight */
	{0xf1ebdd, 0x1c1d22, 0xc2431c, 0x2f5f8f}, /* Pencil */
	{0x071a45, 0xf4f8ff, 0x8fc1ff, 0xffd27a}, /* Cyanotype */
};

/* Its light, its wear and its colours picked to go together. */
void flux_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	Flux *f = &p->flux;
	throw_group(thrown, &OWN, f);
	Rng by = rng_make(floor(rng_next(rng) * 1e9));
	const int set = pick_by(rng_next(rng), 10);
	if (throw_chance(&by, 0.92) && !in_set) wear_own(p, OWN_SETS[set]);
	const bool is_bold = throw_chance(&by, 0.15);
	if (p->variant == FLUX_BROKEN && throw_chance(&by, 0.7)) f->slip = throw_between(&by, 0.1, 0.4);
	if (is_bold) p->count = 2, f->burn = 0.4, f->thickness = THROW_OF(&by, 2.5, 4, 6);
	/* Every band that slipped cuts every line once more: no more of them than still move smoothly. */
	FluxPart parts[MOST_FLUX_PARTS];
	double lines = 0;
	for (int i = flux_deal(p->seed, p->variant, parts) - 1; i >= 0; i--) lines += parts[i].lines;
	p->count = (int)between(floor(1400 * 5 / (lines * (f->slip > 0 ? 1 + f->slip_count / 12 : 1))), 2, p->count);
}

enum LinkRead flux_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	if (!member(top, "flux", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !own_of(&m, &OWN, &p->flux) || !flag_of(&m, "dealsParts", &p->flux.deals_parts)) return LINK_NOT;
	return lists_from(&m, &PARTS, 1, &p->flux);
}

void flux_put(Writer *w, const Pattern *p) {
	put_own(w, &OWN, &p->flux, ",\"flux\":{");
	put(w, ",\"dealsParts\":%s", p->flux.deals_parts ? "true" : "false");
	put_lists(w, &PARTS, 1, &p->flux, ",");
	put(w, "}");
}
