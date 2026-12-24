#include <math.h>
#include <string.h>

#include "color.h"
#include "geom.h"
#include "kinds.h"
#include "own.h"

/* A Guilloche's settings, and what each style is composed of: Linjal's patternGuillocheLook.ts. A throw is one of
 * the styles with its parts moved about within what looks good. */

#define NUMBER(name, field, least, most, whole) {name, offsetof(HELD, field), least, most, 0, 0, 1, 1, 0, whole}
#define GROUP(list) {"", list, sizeof list / sizeof *list}

#define HELD Guilloche
static const Own WHOLE[] = {
	{"swell", offsetof(Guilloche, swell), 0, 1, 0, 80, 1, 100, 0.2, false},
	{"relief", offsetof(Guilloche, relief), 0, 2, 75, 140, 1, 100, 1, false},
};
#undef HELD
#define HELD LaceShine
static const Own SHINE[] = {
	NUMBER("strength", strength, 0, 1, false),
	NUMBER("width", width, 0.05, 2, false),
	NUMBER("angle", angle, -360, 360, false),
	NUMBER("place", place, 0, 1, false),
};
#undef HELD
#define HELD LacePart
static const Own PART[] = {
	NUMBER("density", density, 0.2, 4, false),
	NUMBER("loop", loop, 0, 1, false),
	NUMBER("lineScale", line_scale, 0.2, 8, false),
	NUMBER("strength", strength, 0, 1, false),
};
static const Own ROSETTE[] = {
	NUMBER("x", own[ROSETTE_X], 0, 1, false),
	NUMBER("y", own[ROSETTE_Y], 0, 1, false),
	NUMBER("size", own[ROSETTE_SIZE], 0.03, 4, false),
	NUMBER("stretch", own[ROSETTE_STRETCH], 0.25, 4, false),
	NUMBER("turn", own[ROSETTE_TURN], -360, 360, false),
	NUMBER("petalCount", own[ROSETTE_COUNT], 2, 72, true),
	NUMBER("petalDepth", own[ROSETTE_DEPTH], 0, 2, false),
	NUMBER("hole", own[ROSETTE_HOLE], 0, 0.9, false),
};
static const Own BAND[] = {
	NUMBER("width", own[BAND_WIDTH], 0.01, 1, false),
	NUMBER("waveLength", own[WAVE_LENGTH], 0.2, 12, false),
	NUMBER("inset", own[BORDER_INSET], 0, 0.45, false),
	NUMBER("cornerRoundness", own[BORDER_ROUNDNESS], 0, 1, false),
};
static const Own FIELD[] = {
	NUMBER("angle", own[FIELD_ANGLE], -180, 180, false),
	NUMBER("waveLength", own[WAVE_LENGTH], 0.01, 4, false),
	NUMBER("depth", own[FIELD_DEPTH], 0, 3, false),
};
#undef HELD
#define HELD LineWeave
static const Own WEAVE[] = {
	NUMBER("waveCount", wave_count, 1, 600, true),
	NUMBER("depth", depth, 0, 20, false),
	NUMBER("step", step, -1, 1, false),
	NUMBER("run", run, 1, 48, true),
	NUMBER("density", density, 0.05, 6, false),
	NUMBER("loop", loop, -1, 1, false),
	NUMBER("shift", shift, -100, 100, false),
	NUMBER("lineScale", line_scale, 0.2, 8, false),
};
#undef HELD
#define HELD LineRing
static const Own PACE[] = {NUMBER("pace", pace, -12, 12, true)};
#undef HELD
#define HELD EdgeWave
static const Own EDGE_WAVE[] = {
	NUMBER("count", count, 1, 400, true),
	NUMBER("depth", depth, -1, 1, false),
	NUMBER("shift", shift, -100, 100, false),
	NUMBER("tip", tip, -1, 1, false),
};
#undef HELD
static const Own TONE[] = {{"tone", 0, 0, 1, 0, 0, 1, 1, 0, false}};
static const Own PLACE[] = {{"x", 0, -1, 2, 0, 0, 1, 1, 0, false}, {"y", sizeof(double), -1, 2, 0, 0, 1, 1, 0, false}};
static const OwnGroup OWN_WHOLE = {"guilloche.", WHOLE, 2}, OWN_SHINE = GROUP(SHINE), OWN_PART = GROUP(PART), OWN_WEAVE = GROUP(WEAVE),
	OWN_PACE = GROUP(PACE);

static const char *const DESIGN_NAMES[3][DESIGNS] = {
	{"silk", "waves", "moire", "net", "grain", "basket"},
	{"braid", "scallops", "chain", "lace", "loops", "grain"},
	{"lace", "petals", "star", "bloom", "loops", "wheel"},
};
static const char *const INKING_NAMES[INKINGS] = {"strands", "rings", "outward", "across"};
static const char *const WEAVING_NAMES[WEAVINGS] = {"strands", "courses", "rays"};

static const struct {
	const char *name;
	int most, designs;
	OwnGroup own;
	const char *flag; /* what `is_behind` is called */
	double usual[PART_OWN];
} SORTS[PART_SORTS] = {
	[FIELDS] = {"fields", MOST_FIELDS, 0, GROUP(FIELD), NULL, {0, 0.8, 1}},
	[RIBBONS] = {"ribbons", MOST_RIBBONS, 1, {"", BAND, 2}, NULL, {0.08, 1.6}},
	[ROSETTES] = {"rosettes", MOST_ROSETTES, 2, GROUP(ROSETTE), "isBehind", {0.5, 0.5, 0.8, 1, 0, 12, 1, 0.2}},
	[BORDERS] = {"borders", MOST_BORDERS, 1, GROUP(BAND), "clearsOutside", {0.08, 1.6, 0.05, 0.2}},
};

static const LaceShine USUAL_SHINE = {.id = "l1", .strength = 0.6, .width = 0.5, .angle = 30, .place = 0.35};

/* Its parts go by the style, so whoever asks for one puts them in. */
Guilloche guilloche_default(void) {
	Guilloche g = {.relief = 1, .shine_count = 1, .shines = {USUAL_SHINE}};
	g.shines[0].strength = 0;
	return g;
}

static int part_count(const Guilloche *g) { return g->counts[FIELDS] + g->counts[RIBBONS] + g->counts[ROSETTES] + g->counts[BORDERS]; }

/* One more part, whose sort can't come before that of the one before it. */
static LacePart *new_part(Guilloche *g, int sort) {
	LacePart *part = &g->parts[part_count(g)];
	*part = (LacePart){.is_backed = true, .density = 1, .line_scale = 1, .strength = 1};
	memcpy(part->own, SORTS[sort].usual, sizeof part->own);
	g->counts[sort]++;
	return part;
}

/* Room for some more numbers, or NULL. */
static double *new_numbers(Laces *laces, int count) {
	if (laces->number_count + count > MOST_LACE_NUMBERS) return NULL;
	laces->number_count += count;
	return &laces->numbers[laces->number_count - count];
}

/* --- What each style is composed of --- */

/* What a composition asks for each of its choices: how it usually is, or a throw. */
typedef struct {
	Rng *rng; /* none for the usual */
	Guilloche *g;
} Deal;

static double to_step(double x, double per) { return js_round(x * per) / per; }

/* In hundredths: usually the first, or thrown between the other two. */
static double share(const Deal *d, int usual, int low, int high) {
	if (!d->rng) return usual / 100.0;
	return to_step(low / 100.0 + rng_next(d->rng) * (high / 100.0 - low / 100.0), 100);
}

static int pick_of(const Deal *d, int count, const uint8_t *items) { return items[d->rng ? pick_by(rng_next(d->rng), count) : 0]; }
#define PICK(...) pick_of(d, (int)sizeof((const uint8_t[]){__VA_ARGS__}), (const uint8_t[]){__VA_ARGS__})

static bool often(const Deal *d, bool usual, double chance) { return d->rng ? rng_next(d->rng) < chance : usual; }

/* `inks` are the halves of the way through the colours that each of them is. */
static LacePart *add_part(const Deal *d, int sort, char letter, int number, int inking, const char *inks) {
	LacePart *part = new_part(d->g, sort);
	part->id[0] = letter;
	part->id[1] = (char)('0' + number);
	part->coloring = (uint8_t)inking;
	part->inks = (Span16){(uint16_t)d->g->laces.number_count, (uint8_t)strlen(inks)};
	for (double *tones = new_numbers(&d->g->laces, part->inks.count); *inks; inks++) *tones++ = (*inks - '0') / 2.0;
	return part;
}

static void add_places(const Deal *d, LacePart *part, const Vec *places, int count) {
	part->points = (Span16){(uint16_t)d->g->laces.number_count, (uint8_t)count};
	memcpy(new_numbers(&d->g->laces, 2 * count), places, (size_t)count * sizeof *places);
}

/* The same places with each drawn towards those beside it, so a composed ribbon bends gently. */
static void run_softly(const Deal *d, LacePart *part, const Vec *places, int count) {
	Vec soft[5];
	for (int i = 0; i < count; i++) {
		soft[i] = places[i];
		if (i > 0 && i + 1 < count)
			soft[i] = (Vec){(places[i - 1].x + 4 * places[i].x + places[i + 1].x) / 6, (places[i - 1].y + 4 * places[i].y + places[i + 1].y) / 6};
		soft[i] = (Vec){to_step(soft[i].x, 100), to_step(soft[i].y, 100)};
	}
	add_places(d, part, soft, count);
}

static double flipped(bool is_so, double x) { return is_so ? 1 - x : x; }

static void compose_banknote(const Deal *d) {
	bool mirrored = often(d, false, 0.5);
	Vec places[5] = {{-0.1, 0.64}, {0.2, share(d, 36, 30, 44)}, {0.45, 0}, {0.72, 0.46}, {1.12, 0.56}};
	places[2].y = share(d, 60, 55, 70);
	for (int i = 0; i < 5; i++) places[i].x = flipped(mirrored, places[i].x);
	LacePart *part = add_part(d, FIELDS, 'f', 1, INKS_ACROSS, "");
	part->design = (uint8_t)PICK(FIELD_SILK, FIELD_SILK, FIELD_MOIRE, FIELD_WAVES);
	part->strength = share(d, 34, 24, 40);
	part->own[WAVE_LENGTH] = share(d, 110, 70, 140);
	part->density = 0.8;
	if (often(d, true, 0.75)) {
		part = add_part(d, RIBBONS, 'n', 1, INKS_ACROSS, "");
		part->design = (uint8_t)PICK(BAND_CHAIN, BAND_CHAIN, BAND_SCALLOPS, BAND_LOOPS);
		part->own[BAND_WIDTH] = share(d, 34, 24, 40);
		part->own[WAVE_LENGTH] = share(d, 190, 140, 240);
		part->strength = 0.75;
		run_softly(d, part, places, 5);
	}
	double size = share(d, 84, 76, 86);
	int design = PICK(ROSETTE_LACE, ROSETTE_LACE, ROSETTE_LACE, ROSETTE_PETALS, ROSETTE_STAR), petals = PICK(12, 8, 9, 10, 14, 16, 18);
	part = add_part(d, ROSETTES, 'r', 1, INKS_RINGS, often(d, false, 0.4) ? "210" : "");
	part->design = (uint8_t)design;
	part->own[ROSETTE_X] = to_step(flipped(mirrored, 0.67), 1000);
	part->own[ROSETTE_SIZE] = size;
	part->own[ROSETTE_COUNT] = petals;
	part = add_part(d, ROSETTES, 'r', 2, INKS_RINGS, "20");
	part->own[ROSETTE_X] = to_step(flipped(mirrored, 0.2), 1000);
	part->own[ROSETTE_SIZE] = share(d, 32, 26, 40);
	part->design = (uint8_t)PICK(ROSETTE_BLOOM, ROSETTE_LOOPS, ROSETTE_LACE, ROSETTE_STAR);
	part->own[ROSETTE_COUNT] = PICK(8, 10, 12);
	part = add_part(d, BORDERS, 'b', 1, INKS_RINGS, "");
	part->design = (uint8_t)PICK(BAND_BRAID, BAND_BRAID, BAND_GRAIN, BAND_CHAIN);
	part->own[BAND_WIDTH] = 0.036;
	part->own[BORDER_INSET] = 0.04;
	part->own[WAVE_LENGTH] = 2;
	part->own[BORDER_ROUNDNESS] = share(d, 2, 0, 12);
	part->is_behind = true;
}

static void compose_medallion(const Deal *d) {
	int petals = PICK(12, 8, 10, 14, 16, 18), design = PICK(ROSETTE_PETALS, ROSETTE_LACE, ROSETTE_STAR, ROSETTE_PETALS, ROSETTE_LOOPS);
	double hole = share(d, 32, 26, 36), x = often(d, false, 0.35) ? PICK(50, 32, 68) / 100.0 : 0.5;
	if (often(d, false, 0.35)) {
		LacePart *field = add_part(d, FIELDS, 'f', 1, INKS_ACROSS, "");
		field->design = (uint8_t)PICK(FIELD_WAVES, FIELD_NET, FIELD_SILK);
		field->strength = 0.16;
	}
	LacePart *back = add_part(d, ROSETTES, 'r', 1, INKS_OUTWARD, "");
	back->own[ROSETTE_SIZE] = share(d, 260, 240, 290);
	back->design = (uint8_t)PICK(ROSETTE_BLOOM, ROSETTE_STAR, ROSETTE_PETALS);
	back->own[ROSETTE_HOLE] = 0.2;
	back->density = 0.5;
	back->strength = share(d, 20, 14, 26);
	back->is_behind = true;
	double size = share(d, 96, 86, 104);
	LacePart *middle = add_part(d, ROSETTES, 'r', 2, design == ROSETTE_LACE ? INKS_RINGS : INKS_OUTWARD, often(d, false, 0.5) ? "210" : "");
	middle->own[ROSETTE_SIZE] = size;
	middle->design = (uint8_t)design;
	middle->own[ROSETTE_HOLE] = hole;
	LacePart *boss = add_part(d, ROSETTES, 'r', 3, INKS_RINGS, "210");
	boss->own[ROSETTE_SIZE] = to_step(hole * 0.88, 100);
	boss->design = (uint8_t)PICK(ROSETTE_LACE, ROSETTE_BLOOM, ROSETTE_STAR);
	boss->own[ROSETTE_HOLE] = 0.24;
	for (LacePart *part = back; part <= boss; part++) {
		part->own[ROSETTE_X] = x;
		part->own[ROSETTE_COUNT] = petals;
	}
}

static void compose_certificate(const Deal *d) {
	bool corners = often(d, true, 0.7);
	double size = share(d, 25, 20, 28);
	int design = PICK(ROSETTE_LACE, ROSETTE_STAR, ROSETTE_BLOOM, ROSETTE_LOOPS), petals = PICK(8, 10, 12);
	LacePart *part = add_part(d, FIELDS, 'f', 1, INKS_ACROSS, "");
	part->design = (uint8_t)PICK(FIELD_WAVES, FIELD_NET, FIELD_SILK, FIELD_MOIRE, FIELD_BASKET);
	part->strength = share(d, 36, 28, 42);
	part->own[WAVE_LENGTH] = share(d, 70, 40, 100);
	/* What's written there still reads: a large one behind, no stronger than a watermark. */
	part = add_part(d, ROSETTES, 'r', 0, INKS_OUTWARD, "");
	part->own[ROSETTE_SIZE] = share(d, 48, 42, 49);
	part->design = (uint8_t)PICK(ROSETTE_PETALS, ROSETTE_LACE, ROSETTE_STAR, ROSETTE_LOOPS);
	part->own[ROSETTE_COUNT] = PICK(16, 12, 14, 18);
	part->own[ROSETTE_HOLE] = 0.16;
	part->strength = share(d, 30, 24, 36);
	for (int i = 0; corners && i < 4; i++) {
		part = add_part(d, ROSETTES, 'r', i + 1, INKS_RINGS, "201");
		part->own[ROSETTE_X] = i == 1 || i == 2 ? 0.915 : 0.085;
		part->own[ROSETTE_Y] = i > 1 ? 0.849 : 0.151;
		part->own[ROSETTE_SIZE] = size;
		part->design = (uint8_t)design;
		part->own[ROSETTE_COUNT] = petals;
	}
	part = add_part(d, BORDERS, 'b', 1, INKS_RINGS, "");
	part->design = (uint8_t)PICK(BAND_SCALLOPS, BAND_CHAIN, BAND_LOOPS, BAND_BRAID);
	part->own[BAND_WIDTH] = share(d, 10, 8, 13);
	part->own[BORDER_INSET] = 0.07;
	part->own[WAVE_LENGTH] = share(d, 100, 80, 140);
	part->own[BORDER_ROUNDNESS] = corners ? 0 : 0.15;
	part->is_behind = often(d, true, 0.8);
	part = add_part(d, BORDERS, 'b', 2, INKS_RINGS, "20");
	part->own[BAND_WIDTH] = 0.022;
	part->own[BORDER_INSET] = 0.215;
	part->own[BORDER_ROUNDNESS] = corners ? 0 : 0.05;
}

static void compose_dial(const Deal *d) {
	static const char *const INKS[] = {"021", "201", ""};
	int petals = PICK(24, 20, 30, 36);
	LacePart *part = add_part(d, ROSETTES, 'r', 1, INKS_RINGS, INKS[PICK(0, 1, 2)]);
	part->own[ROSETTE_SIZE] = 2.36;
	part->design = ROSETTE_WHEEL;
	part->own[ROSETTE_COUNT] = petals;
	part->own[ROSETTE_HOLE] = 0.04;
	part->density = part->line_scale = 1.2;
	part->is_behind = true;
	if (!often(d, true, 0.8)) return;
	part = add_part(d, ROSETTES, 'r', 2, INKS_RINGS, "21");
	part->own[ROSETTE_Y] = 0.72;
	part->own[ROSETTE_SIZE] = share(d, 32, 26, 34);
	part->design = ROSETTE_WHEEL;
	part->own[ROSETTE_COUNT] = PICK(8, 10, 12);
	part->own[ROSETTE_HOLE] = 0.06;
}

/* Two ribbons across each other. */
static void compose_waves(const Deal *d) {
	bool is_flipped = often(d, false, 0.5);
	Vec places[4] = {{-0.1, 0}, {0.3, 0}, {0.65, 0.3}, {1.12, 0}};
	LacePart *part = add_part(d, RIBBONS, 'n', 1, INKS_ACROSS, "");
	part->design = (uint8_t)PICK(BAND_SCALLOPS, BAND_CHAIN, BAND_BRAID);
	part->own[BAND_WIDTH] = share(d, 70, 50, 80);
	part->own[WAVE_LENGTH] = share(d, 150, 110, 190);
	part->is_backed = false;
	places[0].y = share(d, 30, 20, 40);
	places[1].y = share(d, 50, 40, 60);
	places[3].y = share(d, 60, 40, 70);
	for (int i = 0; i < 4; i++) places[i].y = flipped(is_flipped, places[i].y);
	run_softly(d, part, places, 4);
	part = add_part(d, RIBBONS, 'n', 2, INKS_ACROSS, "210");
	part->design = (uint8_t)PICK(BAND_CHAIN, BAND_SCALLOPS);
	part->own[BAND_WIDTH] = share(d, 50, 36, 60);
	part->own[WAVE_LENGTH] = share(d, 170, 130, 220);
	part->is_backed = false;
	places[2].x = 0.6;
	places[0].y = share(d, 85, 70, 90);
	places[1].y = 0.55;
	places[2].y = share(d, 75, 65, 85);
	places[3].y = share(d, 35, 25, 50);
	for (int i = 0; i < 4; i++) places[i].y = flipped(is_flipped, places[i].y);
	run_softly(d, part, places, 4);
}

static void compose_lace(const Deal *d) {
	static const struct {
		uint8_t x[3], y[3], size[3], designs[4], design_count, petals[4], petal_count;
		const char *inks;
	} ROWS[3] = {
		{{16, 10, 24}, {86, 70, 95}, {150, 130, 170}, {ROSETTE_LACE, ROSETTE_LACE, ROSETTE_STAR, ROSETTE_PETALS}, 4, {18, 16, 20, 24}, 4, ""},
		{{86, 78, 92}, {12, 5, 25}, {110, 90, 125}, {ROSETTE_LOOPS, ROSETTE_BLOOM, ROSETTE_LACE}, 3, {16, 12, 14}, 3, "120"},
		{{61, 56, 68}, {74, 68, 82}, {50, 36, 56}, {ROSETTE_STAR, ROSETTE_PETALS, ROSETTE_BLOOM, ROSETTE_LACE}, 4, {12, 8, 10, 16}, 4, "20"},
	};
	bool mirrored = often(d, false, 0.5);
	for (int i = 0; i < 3; i++) {
		LacePart *part = add_part(d, ROSETTES, 'r', i + 1, INKS_RINGS, ROWS[i].inks);
		part->own[ROSETTE_X] = to_step(flipped(mirrored, share(d, ROWS[i].x[0], ROWS[i].x[1], ROWS[i].x[2])), 1000);
		part->own[ROSETTE_Y] = share(d, ROWS[i].y[0], ROWS[i].y[1], ROWS[i].y[2]);
		part->own[ROSETTE_SIZE] = share(d, ROWS[i].size[0], ROWS[i].size[1], ROWS[i].size[2]);
		part->design = (uint8_t)pick_of(d, ROWS[i].design_count, ROWS[i].designs);
		part->own[ROSETTE_COUNT] = pick_of(d, ROWS[i].petal_count, ROWS[i].petals);
	}
}

/* Bands from one end to the middle, and the same the other way round from there to the other end. */
static void compose_friezes(const Deal *d) {
	enum { HALF = 4, ACROSS = 2 * HALF + 1 };
	const double gap = 0.032, whole = 16.0 / 9;
	int wide = PICK(BAND_LACE, BAND_BRAID, BAND_CHAIN), thin = PICK(BAND_BRAID, BAND_GRAIN), middle = PICK(BAND_CHAIN, BAND_LACE, BAND_BRAID);
	struct {
		int design;
		double width, wave_length;
		const char *inks;
	} half[HALF + 1] = {{wide, 0.3, 0, "01"}, {thin, 0.05, 1.6, "2"}, {BAND_SCALLOPS, 0.15, 0, "10"}, {thin, 0.05, 1.6, "2"}, {middle, 0.42, 0, "02"}};
	half[0].wave_length = share(d, 100, 80, 130);
	half[2].wave_length = share(d, 120, 90, 150);
	bool is_whole = often(d, true, 0.7);
	half[HALF].wave_length = share(d, 110, 80, 150);
	double along = -gap;
	for (int i = 0; i < ACROSS; i++) along += half[i > HALF ? ACROSS - 1 - i : i].width + gap;
	double at = (whole - along) / 2;
	for (int i = 0; i < ACROSS; i++) {
		int from = i > HALF ? ACROSS - 1 - i : i;
		LacePart *part = add_part(d, RIBBONS, 'n', i + 1, is_whole ? INKS_RINGS : INKS_ACROSS, is_whole ? half[from].inks : "");
		part->design = (uint8_t)half[from].design;
		part->own[BAND_WIDTH] = half[from].width;
		part->own[WAVE_LENGTH] = half[from].wave_length;
		double x = to_step((at + half[from].width / 2) / whole, 1000);
		at += half[from].width + gap;
		add_places(d, part, (const Vec[]){{x, i > HALF ? 1.05 : -0.05}, {x, i > HALF ? -0.05 : 1.05}}, 2);
	}
}

static void compose_corona(const Deal *d) {
	static const char *const INKS[] = {"0", "10", "21", "02"};
	int petals = PICK(16, 12, 14, 18, 20);
	double x = often(d, false, 0.4) ? PICK(34, 66) / 100.0 : 0.5;
	bool has_inks = often(d, true, 0.6);
	for (int i = 0; i < 4; i++) {
		LacePart *part = add_part(d, ROSETTES, 'r', i + 1, INKS_RINGS, has_inks ? INKS[i] : "");
		part->own[ROSETTE_X] = x;
		part->own[ROSETTE_SIZE] = i == 0 ? 3.3 : i == 1 ? share(d, 206, 190, 220) : i == 2 ? share(d, 124, 110, 130) : 0.5;
		part->own[ROSETTE_HOLE] = (const double[]){0.55, 0.5, 0.44, 0.36}[i];
		part->design = (uint8_t)(i == 0 ? PICK(ROSETTE_PETALS, ROSETTE_LOOPS, ROSETTE_STAR) : i == 1 ? PICK(ROSETTE_LACE, ROSETTE_PETALS) :
			i == 2 ? PICK(ROSETTE_PETALS, ROSETTE_STAR, ROSETTE_LACE) : PICK(ROSETTE_LACE, ROSETTE_BLOOM, ROSETTE_LOOPS));
		part->own[ROSETTE_COUNT] = petals;
		/* What's added lies over all but the one in the middle, or nothing of it would show. */
		part->is_behind = i < 3;
	}
}

static void (*const COMPOSED[])(const Deal *) = {compose_banknote, compose_medallion, compose_certificate, compose_dial,
	compose_waves, compose_lace, compose_friezes, compose_corona};

/* --- Thrown at random --- */

/* The colours made for it: the paper or the metal first, then the inks. */
enum { SET_MOST = 4 };
static const uint32_t OWN_SETS[][SET_MOST] = {
	{0xf1efe3, 0x1d5b4c, 0xb4532f, 0x2c4f86}, /* Treasury */
	{0x0c1322, 0x8fb0c9, 0xe9d9a6, 0xc08a3a}, /* Night gold */
	{0xe9f0f4, 0x173e74, 0x2a8d9c, 0xc2557a}, /* Bond blue */
	{0x260b13, 0xf3d9c2, 0xe08f6c, 0xa8324a}, /* Garnet */
	{0xf4ead6, 0x5a3320, 0xa8682c, 0x8a2b2b}, /* Sepia */
	{0xf3eef6, 0x4b2a7b, 0xb03a7c, 0x2f6f9f}, /* Amethyst */
	{0x071f1a, 0xe4f0d8, 0x4fbf95, 0xd6b25e}, /* Emerald */
	{0x15181d, 0xeef2f5, 0x9db0c0},           /* Steel */
	{0xf5f3ec, 0x1b2a41},                     /* One ink */
};

void guilloche_throw(Pattern *p, uint32_t thrown, Rng *rng, bool in_set) {
	Guilloche *g = &p->guilloche;
	const Deal deal = {rng, g}, *d = &deal;
	throw_group(thrown, &OWN_WHOLE, g);
	p->variant = PICK(0, 1, 2, 3, 4, 5, 6, 7);
	COMPOSED[p->variant](d);
	/* A dial has the most lines, and swelling ones take twice the drawing. */
	const bool is_dial = p->variant == GUILLOCHE_DIAL, swells = !is_dial && often(d, false, 0.2);
	/* It's metal too: pale lines on a dark ground, which paper would wash out. */
	const bool is_own = is_dial || often(d, true, 0.9);
	int set = is_dial ? PICK(1, 3, 6, 7) : PICK(0, 1, 2, 3, 4, 5, 6, 7, 8);
	if (is_own && !in_set) {
		p->set = SET_ITS_OWN;
		p->color_count = 0;
		memset(p->colors, 0, sizeof p->colors);
		for (int i = 0; i < SET_MOST && OWN_SETS[set][i]; i++) {
			uint32_t hex = OWN_SETS[set][i];
			p->colors[p->color_count++] = (Rgba){(uint8_t)(hex >> 16), (uint8_t)(hex >> 8), (uint8_t)hex, 255};
		}
	}
	/* Metal shines, and gold on a dark ground does; ink on paper only now and then. */
	bool is_lit = often(d, false, is_dial ? 0.85 : color_lightness(p->colors[0]) < 0.5 ? 0.4 : 0.12);
	LaceShine *shine = &g->shines[0];
	shine->strength = is_lit ? share(d, 50, 40, 80) : 0;
	shine->width = share(d, 60, 45, 90);
	shine->angle = PICK(25, 35, 45, 60);
	shine->place = share(d, 35, 20, 80);
	p->size = PICK(6, 7, 7, 8);
	p->line_width = swells ? 1.6 : PICK(8, 9, 10) / 10.0;
	p->line = L_SOLID;
	g->swell = swells ? 0.8 : 0;
}

/* --- In links --- */

/* Goes by the things in a list, each with a name of its own. */
typedef struct {
	Reader r;
	Members item;
	char ids[MOST_ROSETTES][ID_ROOM];
	int count, most;
	bool is_bad;
} Items;

/* False if there's no such list. */
static bool items_begin(Items *items, const Members *m, const char *name, int most) {
	items->count = 0;
	items->most = most;
	if (!member(m, name, &items->r)) return items->is_bad = false;
	items->is_bad = !next_is(&items->r, '[');
	return true;
}

/* The next one, unless that was the last or there's something wrong with it. */
static bool items_next(Items *items) {
	char id[ID_ROOM];
	bool more;
	if (items->is_bad) return false;
	items->is_bad = !next_item(&items->r, items->count == 0, &items->item, id, &more);
	if (items->is_bad || !more) return false;
	items->is_bad = items->count == items->most;
	for (int i = 0; i < items->count; i++) items->is_bad |= strcmp(items->ids[i], id) == 0;
	if (items->is_bad) return false;
	strcpy(items->ids[items->count++], id);
	return true;
}

/* A list of things that are only numbers. Those are all together, so nothing else may be read in between. */
static enum LinkRead numbers_from(const Members *m, const char *name, const Own *own, int each, const double *usual, int most, Laces *laces, Span16 *span) {
	Items items;
	OwnGroup group = {"", own, each};
	if (!items_begin(&items, m, name, most)) return LINK_READ;
	span->first = (uint16_t)laces->number_count;
	while (items_next(&items)) {
		double *to = new_numbers(laces, each);
		if (!to) return LINK_OTHER;
		Reader r;
		for (int i = 0; i < each; i++) {
			if (!usual && !member(&items.item, own[i].name, &r)) return LINK_NOT;
			to[i] = usual ? usual[i] : 0;
		}
		if (!own_of(&items.item, &group, to)) return LINK_NOT;
	}
	span->count = (uint8_t)items.count;
	return items.is_bad ? LINK_NOT : LINK_READ;
}

static enum LinkRead inks_from(const Members *m, Laces *laces, Span16 *span) {
	return numbers_from(m, "inks", TONE, 1, (const double[]){0}, 8, laces, span);
}

static enum LinkRead choice_from(const Members *m, const char *name, const char *const *names, int count, uint8_t *value) {
	int chosen = *value;
	enum LinkRead read = name_of(m, name, names, count, &chosen);
	*value = (uint8_t)chosen;
	return read;
}

static enum LinkRead weaves_from(const Members *m, Laces *laces, LineRing *ring) {
	Items items;
	enum LinkRead read = LINK_READ;
	if (!items_begin(&items, m, "weaves", 6)) return read;
	ring->weaves.first = (uint16_t)laces->weave_count;
	while (read == LINK_READ && items_next(&items)) {
		if (laces->weave_count == MOST_LACE_WEAVES) return LINK_OTHER;
		LineWeave *weave = &laces->weaves[laces->weave_count++];
		*weave = (LineWeave){.wave_count = 12, .depth = 0.5, .run = 1, .density = 1, .line_scale = 1};
		if (!own_of(&items.item, &OWN_WEAVE, weave)) return LINK_NOT;
		read = choice_from(&items.item, "kind", WEAVING_NAMES, WEAVINGS, &weave->kind);
		if (read == LINK_READ) read = inks_from(&items.item, laces, &weave->inks);
	}
	ring->weaves.count = (uint8_t)items.count;
	return items.is_bad ? LINK_NOT : read;
}

static const char *const SIDE_NAMES[] = {"inner", "outer"};

static enum LinkRead rings_from(const Members *m, Laces *laces, Span16 *span) {
	Items items;
	enum LinkRead read = LINK_READ;
	if (!items_begin(&items, m, "rings", 12)) return read;
	span->first = (uint16_t)laces->ring_count;
	while (read == LINK_READ && items_next(&items)) {
		if (laces->ring_count == MOST_LACE_RINGS) return LINK_OTHER;
		LineRing *ring = &laces->rings[laces->ring_count++];
		*ring = (LineRing){.at = {0.5, 0.5}, .pace = 1};
		if (!own_of(&items.item, &OWN_PACE, ring)) return LINK_NOT;
		for (int side = 0; side < 2 && read == LINK_READ; side++) {
			Reader r;
			Members edge;
			if (!member(&items.item, SIDE_NAMES[side], &r)) {
				ring->at[side] = side ? 1 : 0.5;
				continue;
			}
			if (!read_object(&r, &edge) || !number_of(&edge, "at", 0, 1, &ring->at[side])) return LINK_NOT;
			read = numbers_from(&edge, "waves", EDGE_WAVE, 4, (const double[]){12, 0.1, 0, 0}, 6, laces, &ring->waves[side]);
		}
		if (read == LINK_READ) read = weaves_from(&items.item, laces, ring);
		if (read == LINK_READ) read = inks_from(&items.item, laces, &ring->inks);
	}
	span->count = (uint8_t)items.count;
	return items.is_bad ? LINK_NOT : read;
}

static enum LinkRead part_from(const Members *m, int sort, Laces *laces, LacePart *part) {
	if (!own_of(m, &OWN_PART, part) || !own_of(m, &SORTS[sort].own, part) || !flag_of(m, "isBacked", &part->is_backed) ||
		!flag_of(m, "isPlaced", &part->is_placed) || (SORTS[sort].flag && !flag_of(m, SORTS[sort].flag, &part->is_behind)))
		return LINK_NOT;
	enum LinkRead read = choice_from(m, "design", DESIGN_NAMES[SORTS[sort].designs], DESIGNS, &part->design);
	if (read == LINK_READ) read = choice_from(m, "coloring", INKING_NAMES, INKINGS, &part->coloring);
	if (read == LINK_READ) read = inks_from(m, laces, &part->inks);
	if (read == LINK_READ) read = rings_from(m, laces, &part->rings);
	if (sort != RIBBONS || read != LINK_READ) return read;
	Reader r;
	if (!member(m, "points", &r)) {
		static const double USUAL[] = {-0.05, 0.7, 0.35, 0.4, 0.65, 0.62, 1.05, 0.3};
		part->points = (Span16){(uint16_t)laces->number_count, 4};
		double *to = new_numbers(laces, 8);
		if (!to) return LINK_OTHER;
		memcpy(to, USUAL, sizeof USUAL);
		return LINK_READ;
	}
	read = numbers_from(m, "points", PLACE, 2, NULL, 12, laces, &part->points);
	return read == LINK_READ && part->points.count < 2 ? LINK_NOT : read;
}

enum LinkRead guilloche_from(const Members *top, Pattern *p) {
	Reader r;
	Members m = {.count = 0};
	Items items;
	Guilloche *g = &p->guilloche;
	if (member(top, "guilloche", &r) && !read_word(&r, "null") && !next_is(&r, '[') && !read_object(&r, &m)) return LINK_NOT;
	if (!own_of(&m, &OWN_WHOLE, g)) return LINK_NOT;
	if (items_begin(&items, &m, "shines", MOST_LOTS)) {
		while (items_next(&items)) {
			LaceShine *shine = &g->shines[items.count - 1];
			*shine = USUAL_SHINE;
			if (!own_of(&items.item, &OWN_SHINE, shine)) return LINK_NOT;
		}
		if (items.is_bad) return LINK_NOT;
		g->shine_count = items.count;
	}
	/* A link that names none of its parts has those its style is composed of. */
	bool any = false;
	for (int sort = 0; sort < PART_SORTS; sort++) any |= member(&m, SORTS[sort].name, &r) && !read_word(&r, "null");
	if (!any) {
		COMPOSED[p->variant](&(Deal){NULL, g});
		return LINK_READ;
	}
	for (int sort = 0; sort < PART_SORTS; sort++) {
		if (!items_begin(&items, &m, SORTS[sort].name, SORTS[sort].most)) continue;
		while (items_next(&items)) {
			LacePart *part = new_part(g, sort);
			strcpy(part->id, items.ids[items.count - 1]);
			enum LinkRead read = part_from(&items.item, sort, &g->laces, part);
			if (read != LINK_READ) return read;
		}
		if (items.is_bad) return LINK_NOT;
	}
	return LINK_READ;
}

/* What's in the lists of a part has no name that says anything, so it's numbered as Linjal does. */
static void put_numbers(Writer *w, const char *name, char letter, const Own *own, int each, const Laces *laces, Span16 span) {
	const OwnGroup group = {"", own, each};
	put(w, ",\"%s\":[", name);
	for (int i = 0; i < span.count; i++) {
		put(w, "%s{\"id\":\"%c%d\"", i ? "," : "", letter, i + 1);
		put_own(w, &group, &laces->numbers[span.first + i * each], ",");
		put(w, "}");
	}
	put(w, "]");
}

static const char *said(bool is_so) { return is_so ? "true" : "false"; }

static void put_rings(Writer *w, const Laces *laces, Span16 rings) {
	put(w, ",\"rings\":[");
	for (int i = 0; i < rings.count; i++) {
		const LineRing *ring = &laces->rings[rings.first + i];
		put(w, "%s{\"id\":\"r%d\"", i ? "," : "", i + 1);
		for (int side = 0; side < 2; side++) {
			put(w, ",\"%s\":{\"at\":%.10g", SIDE_NAMES[side], ring->at[side]);
			put_numbers(w, "waves", 'w', EDGE_WAVE, 4, laces, ring->waves[side]);
			put(w, "}");
		}
		put(w, ",\"weaves\":[");
		for (int k = 0; k < ring->weaves.count; k++) {
			const LineWeave *weave = &laces->weaves[ring->weaves.first + k];
			put(w, "%s{\"id\":\"s%d\",\"kind\":\"%s\"", k ? "," : "", k + 1, WEAVING_NAMES[weave->kind]);
			put_own(w, &OWN_WEAVE, weave, ",");
			put_numbers(w, "inks", 'i', TONE, 1, laces, weave->inks);
			put(w, "}");
		}
		put(w, "]");
		put_own(w, &OWN_PACE, ring, ",");
		put_numbers(w, "inks", 'i', TONE, 1, laces, ring->inks);
		put(w, "}");
	}
	put(w, "]");
}

/* In the order that Linjal's schema has them in. */
void guilloche_put(Writer *w, const Pattern *p) {
	const Guilloche *g = &p->guilloche;
	const LacePart *part = g->parts;
	for (int sort = 0; sort < PART_SORTS; sort++) {
		put(w, "%s\"%s\":[", sort ? "]," : ",\"guilloche\":{", SORTS[sort].name);
		for (int i = 0; i < g->counts[sort]; i++, part++) {
			put(w, "%s{\"id\":\"%s\"", i ? "," : "", part->id);
			put_own(w, &OWN_PART, part, ",");
			put(w, ",\"coloring\":\"%s\"", INKING_NAMES[part->coloring]);
			put_numbers(w, "inks", 'i', TONE, 1, &g->laces, part->inks);
			put(w, ",\"isBacked\":%s", said(part->is_backed));
			put_rings(w, &g->laces, part->rings);
			put(w, ",\"isPlaced\":%s,\"design\":\"%s\"", said(part->is_placed), DESIGN_NAMES[SORTS[sort].designs][part->design]);
			put_own(w, &SORTS[sort].own, part, ",");
			if (sort == RIBBONS) put_numbers(w, "points", 'p', PLACE, 2, &g->laces, part->points);
			if (SORTS[sort].flag) put(w, ",\"%s\":%s", SORTS[sort].flag, said(part->is_behind));
			put(w, "}");
		}
	}
	put(w, "],");
	put_own(w, &OWN_WHOLE, g, "");
	put(w, ",\"shines\":[");
	for (int i = 0; i < g->shine_count; i++) {
		put(w, "%s{\"id\":\"%s\"", i ? "," : "", g->shines[i].id);
		put_own(w, &OWN_SHINE, &g->shines[i], ",");
		put(w, "}");
	}
	put(w, "]}");
}
