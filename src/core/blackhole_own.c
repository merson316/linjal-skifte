#include "kinds.h"
#include "throws.h"

/* What Black hole is given: its settings, what a random throw makes, and its part of a link. */

#define PLAIN(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, false}
#define WHOLE(name, field, least, most) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, true}
#define THROWN(name, field, least, most, low, high, step) {name, offsetof(HELD, field), least, most, low, high, step, 100, 1, false}
#define GROUP(list) {PATH, list, sizeof list / sizeof *list}
static const char PATH[] = "blackHole.";

/* In the order that Linjal's schema has them in, with its choices between them. */
#define HELD BlackHole
static const Own LIGHT[] = {
	PLAIN("holeScale", hole_scale, 0.1, 5),
	PLAIN("bend", bend, 0, 3),
	THROWN("lopsided", lopsided, 0, 2, 50, 120, 1),
	THROWN("diskFade", disk_fade, 0, 1, 15, 80, 1),
	THROWN("thickness", thickness, 0, 1, 20, 90, 1),
	THROWN("ringStrength", ring_strength, 0, 3, 40, 140, 5),
	{"ringCount", offsetof(BlackHole, ring_count), 1, 80, 10, 44, 1, 1, 1, true},
	THROWN("ringContrast", ring_contrast, 0, 1, 15, 80, 1),
	PLAIN("angularity", angularity, 0, 1),
	THROWN("streaks", streaks, 0, 1, 10, 85, 1),
	THROWN("streakLength", streak_length, 0, 1, 15, 90, 1),
	WHOLE("armCount", arm_count, 0, 12),
	THROWN("armStrength", arm_strength, 0, 1, 50, 100, 1),
	PLAIN("armWinding", arm_winding, -6, 6),
	WHOLE("waveCount", wave_count, 0, 24),
	THROWN("waveStrength", wave_strength, 0, 1, 40, 100, 1),
	THROWN("haze", haze, 0, 2, 0, 30, 1),
	THROWN("brightness", brightness, 0.05, 6, 90, 170, 5),
	THROWN("contrast", contrast, 0.1, 4, 90, 130, 5),
};
static const Own SKY[] = {
	PLAIN("skyStrength", sky_strength, 0, 2),
	PLAIN("skyScale", sky_scale, 0.1, 8),
	PLAIN("skyAngle", sky_angle, -360, 360),
};
static const Own SIGNAL[] = {
	THROWN("dithering", dithering, 0, 1, 80, 100, 1),
	THROWN("noise", noise, 0, 1, 0, 20, 1),
	PLAIN("slip", slip, 0, 1),
	PLAIN("ghostStrength", ghost_strength, 0, 1),
	THROWN("ghostShift", ghost_shift, -1, 1, -8, 8, 1),
	PLAIN("lostRows", lost_rows, 0, 1),
	PLAIN("washed", washed, 0, 1),
};
#undef HELD
#define HELD DarkHole
static const Own HOLE[] = {
	PLAIN("x", x, -1, 2),
	PLAIN("y", y, -1, 2),
	PLAIN("size", size, 0.01, 3),
	PLAIN("tilt", tilt, -180, 180),
	PLAIN("turn", turn, -360, 360),
	PLAIN("inner", inner, 0.2, 8),
	PLAIN("outer", outer, 0.3, 20),
	PLAIN("light", light, 0, 4),
	PLAIN("jetStrength", jet_strength, 0, 3),
	PLAIN("jetLength", jet_length, 0.5, 40),
};
#undef HELD
static const OwnGroup OWN[] = {GROUP(LIGHT), GROUP(SKY), GROUP(SIGNAL)};
static const char *const SKIES[] = {"stars", "cloud", "stripes", "grid", "rings", "checks", "none"}, *const COLORINGS[] = {"light", "side", "distance"},
	*const MARKS[] = {"specks", "dots", "ink", "scan", "orbits"};
const DarkHole USUAL_HOLE = {.x = 0.5, .y = 0.5, .size = 0.22, .tilt = 80, .turn = -7, .inner = 1.15, .outer = 5.4, .light = 1, .jet_length = 9};
static const OwnList HOLES = {"holes", offsetof(BlackHole, holes), offsetof(BlackHole, hole_count), sizeof(DarkHole), MOST_HOLES, &USUAL_HOLE, GROUP(HOLE),
	.placed_at = offsetof(DarkHole, is_reversed), .flag = "isReversed"};

BlackHole black_hole_default(void) {
	return (BlackHole){.deals_holes = true, .hole_scale = 1, .bend = 1, .lopsided = 0.8, .disk_fade = 0.45, .thickness = 0.5, .ring_strength = 0.8,
		.ring_count = 26, .ring_contrast = 0.45, .streaks = 0.5, .streak_length = 0.5, .arm_strength = 0.7, .arm_winding = 1.6, .wave_strength = 0.6,
		.haze = 0.12, .brightness = 1.1, .contrast = 1, .sky_strength = 0.8, .sky_scale = 1, .method = D_BAYER8, .dithering = 1, .noise = 0.08,
		.ghost_shift = 0.04};
}

static const uint32_t OWN_SETS[14][6] = {
	{0x0b0b10, 0x6b1f1a, 0xd9622b, 0xf3b04c, 0xfff1cf}, /* Furnace glow */
	{0x0a0f1f, 0x1f3f7a, 0x4f8fd0, 0xbfe3f2, 0xffffff}, /* Blue shift */
	{0x0d0d0f, 0xf2efe6},                               /* Observatory */
	{0xece7da, 0x1b1b20},                               /* Plate negative */
	{0x0c1020, 0xff5a36, 0xffd9a0, 0x7fc8ff},           /* Two sides */
	{0x04120c, 0x0d5a3a, 0x2fc27a, 0xd3ffe0},           /* Green monitor */
	{0x140b03, 0x7a3c06, 0xf08c12, 0xffdf9a},           /* Amber monitor */
	{0x0f0820, 0x4b1f8f, 0xc13fc4, 0xffb3d1, 0xfff4ea}, /* Ultraviolet */
	{0x2a0f1f, 0x8f2f4f, 0xea7f86, 0xffe2d3},           /* Rose quartz */
	{0x07131f, 0x0f5c6e, 0x36b7a0, 0xf6d365, 0xf4552b}, /* Radio map */
	{0xd8321f, 0x1a0b0b, 0xf7e3cf},                     /* Red paper */
	{0xf1e4c6, 0xc9743b, 0x5c2a2e, 0x1f2333},           /* Old atlas */
	{0xe9ecf2, 0x2f55d4, 0x101a4a},                     /* Cobalt print */
	{0x14161c, 0x3f4b6b, 0x8ba0c8, 0xeef1f3},           /* Moonstone */
};

/* What a style asks for besides its holes, by its number; then what changes how all of it looks, and what a poor signal leaves of it. */
enum { BENT = 10, BROAD_RINGS, WAVES, ARMS, SMOOTH_AS_GLASS, IN_THREADS, BURNT_OUT, ONE_SIDE, OUT_OF_STEP, WITH_A_GHOST, PALE, LOSING_ROWS };
#define LOOK(look, how, field, low, high) {offsetof(BlackHole, field), look, how, low, high}
#define SET(look, field, value) LOOK(look, LOOK_SET, field, value, 0)
static const LookThrow LOOKS[] = {
	SET(HOLE_HALO, lopsided, 600), SET(HOLE_HALO, streaks, 650), SET(HOLE_HALO, ring_contrast, 600),
	LOOK(HOLE_CLOSE_UP, LOOK_WHOLE, ring_count, 40, 39), SET(HOLE_CLOSE_UP, disk_fade, 300), SET(HOLE_CLOSE_UP, streak_length, 800),
	SET(HOLE_SWARM, ring_count, 12000),
	SET(HOLE_STORM, arm_count, 3000), SET(HOLE_STORM, arm_strength, 850), SET(HOLE_STORM, arm_winding, 1400), SET(HOLE_STORM, ring_contrast, 200),
	SET(HOLE_STORM, streaks, 600), SET(HOLE_STORM, lopsided, 400),
	SET(HOLE_JETS, haze, 250),
	SET(HOLE_TORN, arm_count, 1000), SET(HOLE_TORN, arm_strength, 1000), SET(HOLE_TORN, arm_winding, 1100), SET(HOLE_TORN, ring_contrast, 150),
	SET(HOLE_TORN, streaks, 700), SET(HOLE_TORN, disk_fade, 120), SET(HOLE_TORN, lopsided, 450),
	SET(HOLE_LENS, haze, 0),
	SET(HOLE_RINGS, bend, 0), SET(HOLE_RINGS, lopsided, 150), LOOK(HOLE_RINGS, LOOK_WHOLE, ring_count, 34, 33), SET(HOLE_RINGS, ring_contrast, 900),
	SET(HOLE_RINGS, streaks, 80), SET(HOLE_RINGS, disk_fade, 50), SET(HOLE_RINGS, thickness, 900),
	LOOK(BROAD_RINGS, LOOK_WHOLE, ring_count, 4, 10), LOOK(BROAD_RINGS, LOOK_BETWEEN, ring_contrast, 800, 1000), LOOK(BROAD_RINGS, LOOK_BETWEEN, streaks, 0, 300),
	LOOK(WAVES, LOOK_WHOLE, wave_count, 3, 12), LOOK(WAVES, LOOK_BETWEEN, wave_strength, 500, 1000),
	LOOK(ARMS, LOOK_WHOLE, arm_count, 1, 6), LOOK(ARMS, LOOK_BETWEEN, arm_strength, 500, 1000), LOOK(ARMS, LOOK_SIGNED, arm_winding, 600, 2400),
	SET(SMOOTH_AS_GLASS, streaks, 0), LOOK(SMOOTH_AS_GLASS, LOOK_BETWEEN, ring_contrast, 0, 250), LOOK(SMOOTH_AS_GLASS, LOOK_BETWEEN, disk_fade, 400, 900),
	SET(IN_THREADS, streaks, 1000), LOOK(IN_THREADS, LOOK_BETWEEN, streak_length, 100, 400), LOOK(IN_THREADS, LOOK_WHOLE, ring_count, 30, 60),
	LOOK(BURNT_OUT, LOOK_BETWEEN, brightness, 1900, 3200), LOOK(BURNT_OUT, LOOK_BETWEEN, haze, 300, 800),
	LOOK(ONE_SIDE, LOOK_BETWEEN, lopsided, 1300, 2000),
	LOOK(OUT_OF_STEP, LOOK_BETWEEN, slip, 150, 700), LOOK(OUT_OF_STEP, LOOK_BETWEEN, lost_rows, 0, 300),
	LOOK(WITH_A_GHOST, LOOK_BETWEEN, ghost_strength, 400, 900), LOOK(WITH_A_GHOST, LOOK_SIGNED, ghost_shift, 20, 90),
	LOOK(PALE, LOOK_BETWEEN, washed, 400, 1000), LOOK(PALE, LOOK_BETWEEN, noise, 150, 350),
	LOOK(LOSING_ROWS, LOOK_BETWEEN, lost_rows, 200, 600), LOOK(LOSING_ROWS, LOOK_BETWEEN, washed, 100, 500),
};
#define THROW_LOOK(look, held) throw_look(&by, LOOKS, sizeof LOOKS / sizeof *LOOKS, look, held)

void black_hole_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	BlackHole *b = &p->black_hole;
	for (int i = 0; i < 3; i++) throw_group(thrown, &OWN[i], b);
	b->drawn_with = CHOICE(thrown, PATH, "drawnWith", HOLE_SPECKS, HOLE_SPECKS, HOLE_SPECKS, HOLE_DOTS, HOLE_INK, HOLE_SCAN, HOLE_ORBITS, HOLE_ORBITS);
	b->coloring = CHOICE(thrown, PATH, "coloring", HOLE_BY_LIGHT, HOLE_BY_LIGHT, HOLE_BY_LIGHT, HOLE_BY_SIDE, HOLE_BY_DISTANCE);
	b->method = CHOICE(thrown, PATH, "method", D_BAYER4, D_BAYER8, D_BAYER8, D_BAYER8, D_DOTS, D_CROSSHATCH, D_NOISE, D_SMOOTH);
	Rng by = rng_make(floor(rng_next(rng) * 1e9));
	const int scene = p->variant, set = pick_by(rng_next(&by), 14);
	Rng still = by;
	throw_look(&still, LOOKS, sizeof LOOKS / sizeof *LOOKS, scene, b);
	if (throw_chance(&by, 0.6)) {
		const int twist = BENT + pick_by(rng_next(&by), 8);
		BlackHole other = *b, *held = scene == HOLE_RINGS ? &other : b; /* that one keeps its own look */
		THROW_LOOK(twist, held);
		if (twist == BENT) {
			const double less = throw_between(&by, 0.3, 0.7), more = throw_between(&by, 1.3, 2);
			held->bend = js_round((rng_next(&by) < 0.5 ? less : more) * 100) / 100;
		}
	}
	if (throw_chance(&by, 0.45)) {
		const int signal = OUT_OF_STEP + pick_by(rng_next(&by), 4);
		THROW_LOOK(signal, b);
	}
	const double sky = rng_next(&by);
	b->sky = scene == HOLE_LENS ? HOLE_CLOUD + pick_by(sky, 5) :
		scene == HOLE_SWARM ? ((const uint8_t[]){HOLE_STARS, HOLE_STARS, HOLE_CLOUD, HOLE_NO_SKY})[pick_by(sky, 4)] :
		((const uint8_t[]){0, 1, 2, 3, 4, 5, 6, HOLE_STARS, HOLE_STARS, HOLE_STARS, HOLE_CLOUD, HOLE_NO_SKY})[pick_by(sky, 12)];
	const bool is_patterned = b->sky > HOLE_CLOUD;
	b->sky_strength = is_patterned && scene != HOLE_LENS ? throw_between(&by, 0.12, 0.4) : throw_between(&by, 0.5, 1);
	b->sky_scale = throw_between(&by, 0.6, 1.8);
	b->sky_strength = js_round(b->sky_strength * 100) / 100, b->sky_scale = js_round(b->sky_scale * 100) / 100;
	b->sky_angle = is_patterned ? THROW_OF(&by, 0, 0, 90, 45, -30, 15) : 0;
	/* Small ones are lost in coarse specks, and large ones take more of them than they need. */
	const double most = scene == HOLE_SWARM ? 3 : scene == HOLE_PAIR || scene == HOLE_JETS ? 4 : 6;
	p->size = js_round(fmin(p->size * (scene == HOLE_CLOSE_UP ? 1.4 : 1), most) * 100) / 100;
	if (throw_chance(&by, 0.85) && !in_set) wear_own(p, OWN_SETS[set]);
}

enum LinkRead black_hole_from(const Members *top, Pattern *p) {
	Reader r;
	Members m;
	BlackHole *b = &p->black_hole;
	if (!member(top, "blackHole", &r)) return LINK_READ;
	if (!read_object(&r, &m) || !flag_of(&m, "dealsHoles", &b->deals_holes)) return LINK_NOT;
	for (int i = 0; i < 3; i++)
		if (!own_of(&m, &OWN[i], b)) return LINK_NOT;
	enum LinkRead read = name_of(&m, "sky", SKIES, HOLE_SKIES, &b->sky);
	if (read == LINK_READ) read = name_of(&m, "coloring", COLORINGS, 3, &b->coloring);
	if (read == LINK_READ) read = name_of(&m, "drawnWith", MARKS, 5, &b->drawn_with);
	if (read == LINK_READ) read = name_of(&m, "method", METHOD_NAMES, 9, &b->method);
	return read == LINK_READ ? lists_from(&m, &HOLES, 1, b) : read;
}

void black_hole_put(Writer *w, const Pattern *p) {
	const BlackHole *b = &p->black_hole;
	put_own(w, &OWN[0], b, ",\"blackHole\":{");
	put(w, ",\"sky\":\"%s\"", SKIES[b->sky]);
	put_own(w, &OWN[1], b, ",");
	put(w, ",\"coloring\":\"%s\",\"drawnWith\":\"%s\",\"method\":\"%s\"", COLORINGS[b->coloring], MARKS[b->drawn_with], METHOD_NAMES[b->method]);
	put_own(w, &OWN[2], b, ",");
	put_lists(w, &HOLES, 1, b, ",");
	put(w, ",\"dealsHoles\":%s}", b->deals_holes ? "true" : "false");
}
