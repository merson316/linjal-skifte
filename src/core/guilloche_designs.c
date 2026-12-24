#include "guilloche_parts.h"

/* What each design of a Guilloche is made of: Linjal's patternGuillocheDesigns.ts, as tables. Everything in one is
 * counted in its petals, or in its waves along it, so its waves, its strands and its edges always meet. */

/* Shares are in thousandths. A number from PICKED on is one of a few, by the seed. */
#define PICKED 20000
#define PICK(which) (PICKED + (which))
#define JUST 100 /* a count from here on is that many more, whatever the petals; others are times the petals */
#define AND_HALF -1 /* and half as many more; -2 and so on are a half of them, a third … */

typedef struct {
	int16_t count, depth, shift, tip;
} WaveRow;
typedef struct {
	int16_t at;
	bool from_rim; /* `at` is counted from the rim in, and depths are of the whole; else both of what's round the hole */
	WaveRow waves[2];
} EdgeRow;
typedef struct {
	int16_t kind, count, depth, step, run, density, loop, shift; /* a run or a density of 0 is 1 */
} WeaveRow;
typedef struct {
	int8_t pace;
	bool is_seldom; /* only there for half the seeds */
	EdgeRow edges[2];
	WeaveRow weaves[2];
} RingRow;
#define BY_COURSES -1 /* a density that has a field's second lines beat against the first */

enum { HALF_MORE, ONE_TWO, FINE_EDGE, HEM_AT, HEM_COUNT, HEM_DEPTH, HEM_TIP, HEM_WAVES, DEEPEST, TWO_ONE, PETAL_TIP, STAR_TIP, STAR_WAVES,
	BLOOM_TIP, BLOOM_WAVES, BLOOM_AT, BLOOM_SHIFT, LOOPS_AT, LOOPS_WAVES, LOOPS_RIM, RAY_WAVES, RAY_DEPTH, GRAIN_DEPTH, GRAIN_STEP, GRAIN_RUN };
static const struct {
	uint8_t by, count; /* which of the seed's four numbers picks it */
	int16_t values[3];
} PICKS[] = {
	[HALF_MORE] = {1, 2, {AND_HALF, 2}}, [ONE_TWO] = {0, 2, {1, 2}}, [FINE_EDGE] = {3, 2, {0, 30}},
	[HEM_AT] = {2, 3, {95, 90, 100}}, [HEM_COUNT] = {2, 3, {3, 4, 2}}, [HEM_DEPTH] = {2, 3, {45, 40, 50}},
	[HEM_TIP] = {2, 3, {-400, -700, -500}}, [HEM_WAVES] = {2, 3, {3, 4, 4}},
	[DEEPEST] = {0, 3, {200, 170, 140}}, [TWO_ONE] = {1, 2, {2, 1}}, [PETAL_TIP] = {2, 3, {-350, 0, -700}},
	[STAR_TIP] = {1, 2, {850, 500}}, [STAR_WAVES] = {2, 2, {2, 1}},
	[BLOOM_TIP] = {1, 2, {0, -500}}, [BLOOM_WAVES] = {0, 3, {-3, -2, -4}}, [BLOOM_AT] = {2, 2, {420, 550}}, [BLOOM_SHIFT] = {3, 2, {0, 500}},
	[LOOPS_AT] = {1, 2, {300, 200}}, [LOOPS_WAVES] = {2, 2, {1, 2}}, [LOOPS_RIM] = {3, 2, {5, 4}},
	[RAY_WAVES] = {0, 3, {JUST + 2, JUST + 1, JUST + 3}}, [RAY_DEPTH] = {0, 3, {1200, 3000, 800}},
	[GRAIN_DEPTH] = {1, 3, {500, 600, 1400}}, [GRAIN_STEP] = {1, 3, {500, 500, 60}}, [GRAIN_RUN] = {1, 3, {1, 4, 1}},
};

#define STRAND(...) {.kind = WEAVE_STRANDS, .count = __VA_ARGS__}
#define COURSE(...) {.kind = WEAVE_COURSES, .count = __VA_ARGS__}
#define STRANDS(...) {STRAND(__VA_ARGS__)}
#define COURSES(...) {COURSE(__VA_ARGS__)}
static const RingRow ROWS[] = {
	/* Rosettes: lace */
	{-1, false, {{60, false, {{1, 50, 500, 0}}}, {520, false, {{1, 90, 0, 0}}}}, STRANDS(PICK(HALF_MORE))},
	{1, false, {{290, false, {{1, 80, 500, 0}}}, {860, false, {{1, 90, 0, 0}, {3, PICK(FINE_EDGE), 0, 0}}}}, STRANDS(PICK(ONE_TWO))},
	{1, false, {{780, false, {{1, 70, 0, 0}}}, {PICK(HEM_AT), true, {{1, 50, 0, 0}, {PICK(HEM_COUNT), PICK(HEM_DEPTH), 0, PICK(HEM_TIP)}}}},
		STRANDS(PICK(HEM_WAVES), .density = 1100)},
	/* petals */
	{-1, false, {{40, false, {{0}}}, {600, false, {{1, 240, 500, 0}}}}, STRANDS(PICK(TWO_ONE))},
	{1, false, {{120, false, {{1, -120, 0, 0}}}, {PICK(DEEPEST), true, {{1, PICK(DEEPEST), 0, PICK(PETAL_TIP)}}}}, STRANDS(1)},
	{1, true, {{0, false, {{0}}}, {90, false, {{0}}}}, STRANDS(4)},
	/* star */
	{-1, false, {{20, false, {{0}}}, {500, false, {{1, 160, 500, 700}}}}, STRANDS(PICK(ONE_TWO))},
	{1, false, {{170, false, {{1, 100, 0, 500}}}, {240, true, {{1, 240, 0, PICK(STAR_TIP)}}}}, STRANDS(PICK(STAR_WAVES))},
	{-1, true, {{520, false, {{1, 60, 500, 0}}}, {300, true, {{1, 130, 500, 600}}}}, STRANDS(1)},
	/* bloom */
	{1, false, {{0, false, {{0}}}, {120, true, {{1, 120, 0, PICK(BLOOM_TIP)}}}}, STRANDS(PICK(BLOOM_WAVES))},
	{-1, false, {{0, false, {{0}}}, {PICK(BLOOM_AT), false, {{1, 100, PICK(BLOOM_SHIFT), 0}}}}, STRANDS(1)},
	/* loops */
	{-1, false, {{0, false, {{0}}}, {560, false, {{0}}}}, STRANDS(PICK(ONE_TWO), .loop = 500, .density = 700)},
	{1, false, {{PICK(LOOPS_AT), false, {{1, 50, 0, 0}}}, {130, true, {{1, 50, 0, 0}}}}, STRANDS(PICK(LOOPS_WAVES), .loop = 600, .density = 600)},
	{-1, false, {{270, true, {{1, 50, 0, 0}}}, {50, true, {{1, 50, 0, 0}}}}, STRANDS(PICK(LOOPS_RIM), .loop = 420, .density = 800)},
	/* wheel */
	{1, false, {{0, false, {{0}}}, {360, false, {{0}}}}, {{.kind = WEAVE_RAYS, .count = PICK(RAY_WAVES), .depth = PICK(RAY_DEPTH)}}},
	{1, false, {{380, false, {{0}}}, {420, false, {{0}}}}, STRANDS(6)},
	{1, false, {{440, false, {{0}}}, {880, false, {{0}}}}, COURSES(6, .depth = PICK(GRAIN_DEPTH), .step = PICK(GRAIN_STEP), .run = PICK(GRAIN_RUN))},
	{1, false, {{900, false, {{0}}}, {0, true, {{0}}}}, {STRAND(5), STRAND(5, .shift = 500)}},
	/* Borders and ribbons: braid */
	{1, false, {{0, false, {{0}}}, {1000, false, {{0}}}}, STRANDS(1)},
	{-1, false, {{280, false, {{0}}}, {720, false, {{0}}}}, STRANDS(2)},
	/* scallops */
	{1, false, {{20, false, {{0}}}, {740, false, {{1, 240, 0, -700}}}}, STRANDS(1)},
	{-1, false, {{0, false, {{0}}}, {200, false, {{0}}}}, STRANDS(3)},
	/* chain */
	{1, false, {{260, false, {{1, -240, 0, 0}}}, {740, false, {{1, 240, 0, 0}}}}, STRANDS(2)},
	{1, false, {{260, false, {{1, 240, 0, 0}}}, {740, false, {{1, -240, 0, 0}}}}, STRANDS(2)},
	/* lace */
	{-1, false, {{130, false, {{1, -50, 0, 0}, {3, -50, 0, -500}}}, {320, false, {{1, -60, 0, 0}}}}, STRANDS(3)},
	{-1, false, {{680, false, {{1, 60, 0, 0}}}, {870, false, {{1, 50, 0, 0}, {3, 50, 0, -500}}}}, STRANDS(3)},
	{-1, false, {{260, false, {{1, -80, 0, 0}}}, {740, false, {{1, 80, 0, 0}}}}, STRANDS(2)},
	/* loops */
	{1, false, {{0, false, {{0}}}, {1000, false, {{0}}}}, STRANDS(2, .loop = 800, .density = 450)},
	/* grain */
	{1, false, {{100, false, {{0}}}, {900, false, {{0}}}}, COURSES(2, .depth = 500, .step = 500)},
	{1, false, {{0, false, {{0}}}, {90, false, {{0}}}}, STRANDS(4)},
	{1, false, {{910, false, {{0}}}, {1000, false, {{0}}}}, STRANDS(4)},
	/* Fields: silk, waves, moire, net, grain and basket */
	{1, false, {{0, false, {{0}}}, {1000, false, {{0}}}}, {COURSE(1, .depth = 6000, .step = 31), COURSE(1, .depth = 6000, .step = -27, .shift = 300)}},
	{1, false, {{0, false, {{0}}}, {1000, false, {{0}}}}, COURSES(1, .depth = 2200, .step = 20)},
	{1, false, {{0, false, {{0}}}, {1000, false, {{0}}}}, {COURSE(1, .depth = 5000), COURSE(1, .depth = 5000, .density = BY_COURSES, .shift = 500)}},
	{1, false, {{0, false, {{0}}}, {1000, false, {{0}}}}, {COURSE(1, .depth = 1600), COURSE(1, .depth = 1600, .shift = 500)}},
	{1, false, {{0, false, {{0}}}, {1000, false, {{0}}}}, COURSES(8, .depth = 500, .step = 500)},
	{1, false, {{0, false, {{0}}}, {1000, false, {{0}}}}, COURSES(4, .depth = 600, .step = 500, .run = 5)},
};
/* Where each design's rows start: the rosettes', the bands', the fields', and the end. */
static const uint8_t STARTS[] = {0, 3, 6, 9, 11, 14, 18, 20, 22, 24, 27, 28, 31, 32, 33, 34, 35, 36, 37};
_Static_assert(sizeof ROWS / sizeof *ROWS == 37, "all of them have a design");

/* The most waves an edge takes, and the most times a line swings: the finest a design goes. */
#define MOST_EDGE_WAVES 400
#define MOST_SWINGS 600

typedef struct {
	double throws[4];
	int petals;
	double hole, deep; /* how deep edges' waves are */
	double swing;      /* and lines', beside what the table says */
	double courses;
} Measures;

static int value_of(const Measures *by, int value) {
	return value < PICKED ? value : PICKS[value - PICKED].values[pick_by(by->throws[PICKS[value - PICKED].by], PICKS[value - PICKED].count)];
}

static double share_of(const Measures *by, int value) { return value_of(by, value) / 1000.0; }

static double count_of(const Measures *by, int value) {
	int n = by->petals, count = value_of(by, value);
	if (count >= JUST) return count - JUST;
	if (count == AND_HALF) return n + fmax(js_round(n / 2.0), 1);
	return count > 0 ? (double)n * count : fmax(js_round((double)n / -count), 2);
}

static Span16 rings_of(Arena *arena, int design, const Measures *by, const Laces **made) {
	Laces *laces = arena_alloc(arena, sizeof *laces);
	*made = laces;
	for (int i = STARTS[design]; i < STARTS[design + 1]; i++) {
		const RingRow *row = &ROWS[i];
		if (row->is_seldom && by->throws[3] < 0.5) continue;
		LineRing *ring = &laces->rings[laces->ring_count++];
		ring->pace = row->pace;
		for (int side = 0; side < 2; side++) {
			const EdgeRow *edge = &row->edges[side];
			double room = edge->from_rim ? 1 : 1 - by->hole, at = share_of(by, edge->at);
			ring->at[side] = clamp(edge->from_rim ? 1 - at * by->deep : by->hole + room * at, 0, 1);
			ring->waves[side].first = (uint16_t)laces->number_count;
			for (int k = 0; k < 2 && edge->waves[k].count; k++) {
				const WaveRow *wave = &edge->waves[k];
				double *to = &laces->numbers[laces->number_count];
				to[0] = fmin(count_of(by, wave->count), MOST_EDGE_WAVES);
				to[1] = share_of(by, wave->depth) * room * by->deep;
				to[2] = share_of(by, wave->shift);
				to[3] = share_of(by, wave->tip);
				laces->number_count += 4;
				ring->waves[side].count++;
			}
		}
		ring->weaves.first = (uint16_t)laces->weave_count;
		for (int k = 0; k < 2 && row->weaves[k].count; k++) {
			const WeaveRow *weave = &row->weaves[k];
			double density = weave->density == BY_COURSES ? 1 + 9 / by->courses : weave->density ? weave->density / 1000.0 : 1;
			laces->weaves[laces->weave_count++] = (LineWeave){.kind = (uint8_t)weave->kind, .wave_count = fmin(count_of(by, weave->count), MOST_SWINGS),
				.depth = share_of(by, weave->depth) * by->swing, .step = share_of(by, weave->step), .run = fmax(value_of(by, weave->run), 1),
				.density = density, .loop = weave->loop / 1000.0, .shift = weave->shift / 1000.0, .line_scale = 1};
			ring->weaves.count++;
		}
	}
	return (Span16){0, (uint8_t)laces->ring_count};
}

Span16 rosette_rings(Arena *arena, const Pattern *p, const LacePart *part, const Laces **laces) {
	*laces = &p->guilloche.laces;
	if (part->rings.count) return part->rings;
	Measures by = {.petals = (int)part->own[ROSETTE_COUNT], .hole = part->own[ROSETTE_HOLE], .deep = part->own[ROSETTE_DEPTH], .swing = 1};
	Rng rng = rng_make((double)p->seed * 7121 + own_place(part->id) * 131 + 5);
	for (int i = 0; i < 4; i++) by.throws[i] = rng_next(&rng);
	return rings_of(arena, part->design, &by, laces);
}

Span16 band_rings(Arena *arena, const Pattern *p, const LacePart *part, int waves, const Laces **laces) {
	*laces = &p->guilloche.laces;
	if (part->rings.count) return part->rings;
	return rings_of(arena, DESIGNS + part->design, &(Measures){.petals = waves, .deep = 1, .swing = 1}, laces);
}

Span16 field_rings(Arena *arena, const Pattern *p, const LacePart *part, int waves, double courses, const Laces **laces) {
	*laces = &p->guilloche.laces;
	if (part->rings.count) return part->rings;
	return rings_of(arena, 2 * DESIGNS + part->design,
		&(Measures){.petals = waves, .deep = 1, .swing = part->own[FIELD_DEPTH], .courses = courses}, laces);
}
