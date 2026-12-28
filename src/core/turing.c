#include <stdlib.h>
#include <string.h>

#include "scene_parts.h"

/* Linjal's Turing: every place on a grid wants to be as the places close by and unlike those further off, and is asked again and
 * again until it settles. From noise that makes mazes, spots and stripes, by how much ink there is and whether one direction
 * counts for more. */

static double clamp(double x, double low, double high) { return fmin(fmax(x, low), high); }

/* What a style starts from. The settings of the same name go on from there. */
typedef struct {
	float ink, along, layers, hollow, wear, bleed, coarse, ink_drift, size_drift;
	uint8_t course, turns;
} Look;

static const Look LOOKS[TURING_STYLES] = {
	[TURING_MAZE] = {.ink = 50},
	[TURING_SPOTS] = {.ink = 19, .bleed = 25},
	[TURING_HOLES] = {.ink = 81, .bleed = -25},
	[TURING_STRIPES] = {.ink = 52, .course = COURSE_WAVES, .along = 100},
	[TURING_FINGERPRINT] = {.ink = 46, .course = COURSE_PRINT, .along = 110},
	[TURING_ROSETTES] = {.ink = 17, .bleed = 65, .hollow = 30, .wear = 55, .coarse = 170},
	[TURING_CIRCUIT] = {.ink = 50, .turns = TURNS_SQUARE},
	[TURING_HONEY] = {.ink = 46, .turns = TURNS_HEX},
	[TURING_RINGS] = {.ink = 50, .course = COURSE_RINGS, .along = 100},
	[TURING_FADE] = {.ink = 50, .ink_drift = 62},
	[TURING_RIDGES] = {.ink = 60, .layers = 4, .coarse = 180},
	[TURING_SCALES] = {.ink = 40, .course = COURSE_STRAIGHT, .along = 90, .size_drift = 40, .ink_drift = -30},
};
/* Its numbers are hundredths. */
#define OF(value) ((double)(value) / 100)

/* --- What the settings come to, everywhere in the picture --- */

typedef struct {
	const Turing *own;
	double w, h, unit, turn, run; /* `run` is how long the picture is along the pattern's angle */
	Vec middle, heading;
	double wave, ink, ink_drift, size_drift, along, turns; /* from one ridge to the next; the turns are 0 when ridges turn as they like */
	int course;
	bool has_course;
	Vec cores[2], deltas[2], middles[5];
	double bow, bend;
	Noise stray;
} Wants;

/* A place on the print, which is turned as a whole. */
static Vec turned(const Wants *o, double x, double y) {
	double dx = x - o->middle.x, dy = y - o->middle.y;
	return (Vec){o->middle.x + dx * o->heading.x - dy * o->heading.y, o->middle.y + dx * o->heading.y + dy * o->heading.x};
}

static Wants wants_of(Maker *m) {
	const Pattern *p = m->p;
	const Turing *own = &p->turing;
	const Look *look = &LOOKS[p->variant];
	Wants o = {.own = own, .w = m->w, .h = m->h, .unit = fmin(m->w, m->h), .turn = p->angle / 360 * TAU, .middle = {m->w / 2, m->h / 2}};
	o.heading = (Vec){cos(o.turn), sin(o.turn)};
	o.run = fabs(o.heading.x) * o.w + fabs(o.heading.y) * o.h;
	/* Finer than this would be too many places. */
	const double finest = sqrt(o.w * o.h / 70000) * 5;
	o.wave = fmax(p->size * 2 * (look->coarse ? OF(look->coarse) : 1), finest);
	o.ink = clamp(OF(look->ink) + own->ink - 0.5, 0.03, 0.97);
	o.ink_drift = clamp(OF(look->ink_drift) + own->ink_drift, -1.2, 1.2);
	o.size_drift = clamp(OF(look->size_drift) + own->size_drift, -1, 1);
	o.course = own->course ? own->course : look->course ? look->course : COURSE_NONE;
	o.along = (o.course == COURSE_NONE ? 0 : look->along ? OF(look->along) : 1) * own->course_strength;
	const int turns = own->turns ? own->turns : look->turns;
	o.turns = turns == TURNS_SQUARE ? TAU / 4 : turns == TURNS_HEX ? TAU / 6 : turns == TURNS_OCTAGON ? TAU / 8 : 0;
	o.has_course = o.along != 0;
	for (int i = 0; i < own->place_count; i++) o.has_course |= own->places[i].kind == PLACE_WHORL;

	Rng rng = rng_make((double)p->seed * 31 + 7);
	for (int i = 0; i < 2; i++) {
		double aside = rng_next(&rng) - 0.5, off = rng_next(&rng);
		o.cores[i] = i ? turned(&o, o.middle.x + aside * o.unit * 0.25, o.middle.y + o.unit * (0.05 + off * 0.12)) :
			turned(&o, o.middle.x + aside * o.unit * 0.1, o.middle.y - o.unit * (0.04 + off * 0.1));
	}
	for (int i = 0; i < 2; i++) {
		double out = 0.42 + rng_next(&rng) * 0.2, down = 0.34 + rng_next(&rng) * 0.2;
		o.deltas[i] = turned(&o, o.middle.x + (i ? 1 : -1) * o.unit * out, o.middle.y + o.unit * down);
	}
	for (int i = 0; i < 5; i++) {
		o.middles[i].x = o.w * (0.12 + 0.76 * rng_next(&rng));
		o.middles[i].y = o.h * (0.12 + 0.76 * rng_next(&rng));
	}
	o.stray = noise_make(m->arena, p->seed + 5.0, o.unit * 0.9, 0.2);
	o.bow = 0.5 + rng_next(&rng) * 0.5;
	o.bend = rng_next(&rng) * TAU;
	return o;
}

/* How far along the pattern's angle a place is, from 0 at one end to 1. */
static double share_along(const Wants *o, Vec at) {
	return 0.5 + ((at.x - o->middle.x) * o->heading.x + (at.y - o->middle.y) * o->heading.y) / o->run;
}

static double far_from(const Wants *o, Vec at, const TuringPlace *place) { return hypot(at.x - place->x * o->w, at.y - place->y * o->h); }

static double falloff(const Wants *o, Vec at, const TuringPlace *place) {
	double share = clamp(1 - far_from(o, at, place) / fmax(place->size * o->unit * 0.5, 1), 0, 1);
	return share * share * (3 - 2 * share) * place->strength;
}

/* What the places of one kind and its opposite add. */
static double added_at(const Wants *o, Vec at, double sum, int more, double by) {
	for (int i = 0; i < o->own->place_count; i++) {
		const TuringPlace *place = &o->own->places[i];
		if (place->kind == more || place->kind == more + 1) sum += (place->kind == more ? by : -by) * falloff(o, at, place);
	}
	return sum;
}

static double ink_at(const Wants *o, Vec at) {
	return added_at(o, at, o->ink + (o->ink_drift != 0 ? o->ink_drift * (share_along(o, at) - 0.5) : 0), PLACE_INK, 0.45);
}

static double size_at(const Wants *o, Vec at) {
	double sum = added_at(o, at, o->size_drift != 0 ? o->size_drift * (share_along(o, at) - 0.5) * 2 : 0, PLACE_COARSE, 1.1);
	return sum == 0 ? 1 : pow(2, sum);
}

/* How far round, in turns, a place is of another. */
static double round_of(Vec at, Vec middle) { return atan2(at.y - middle.y, at.x - middle.x); }

static double way_at(const Wants *o, Vec at) {
	const double lost = (noise_at(&o->stray, at.x, at.y) - 0.5) * 2 * o->own->wander;
	switch (o->course) {
	case COURSE_PRINT: /* each core turns ridges once round by half, each delta back */
		return o->turn + 0.5 * (round_of(at, o->cores[0]) + round_of(at, o->cores[1]) - (round_of(at, o->deltas[0]) + round_of(at, o->deltas[1]))) + lost * 0.6;
	case COURSE_RINGS: {
		int nearest = 0;
		double least = INFINITY;
		for (int i = 0; i < 5; i++) {
			double dx = at.x - o->middles[i].x, dy = at.y - o->middles[i].y, far = dx * dx + dy * dy;
			if (far < least) least = far, nearest = i;
		}
		return round_of(at, o->middles[nearest]) + TAU / 4 + lost;
	}
	case COURSE_WAVES: return o->turn + TAU / 4 + sin(at.x / o->w * TAU * o->bow + o->bend) * 0.45 * o->own->wander + lost * 2.2;
	default: return o->turn + TAU / 4 + lost * 1.6;
	}
}

/* Which way ridges run at a place, and how strongly: as long as that is. */
static Vec course_at(const Wants *o, Vec at) {
	/* Ways are the same turned by half, so they're added up at twice their angle. */
	double way = way_at(o, at) * 2, x = cos(way) * o->along, y = sin(way) * o->along;
	for (int i = 0; i < o->own->place_count; i++) {
		const TuringPlace *one = &o->own->places[i];
		if (one->kind != PLACE_WHORL) continue;
		double by = falloff(o, at, one), round = 2 * (round_of(at, (Vec){one->x * o->w, one->y * o->h}) + TAU / 4), kept = fmax(1 - by, 0);
		/* Close to its middle a ring is too tight to run along, unless it's asked for more. */
		double pull = fmin(by * 1.2, far_from(o, at, one) / o->wave * 0.45 * pow(one->strength, 4));
		x = x * kept + cos(round) * pull;
		y = y * kept + sin(round) * pull;
	}
	double angle = atan2(y, x) / 2, along = fmin(hypot(x, y), 2);
	return (Vec){cos(angle) * along, sin(angle) * along};
}

/* What there is at first, beside the noise. */
static double start_at(const Wants *o, Vec at) {
	const double dx = at.x - o->middle.x, dy = at.y - o->middle.y;
	switch (o->own->starts_from) {
	case STARTS_MIDDLE: return cos(hypot(dx, dy) / o->wave * TAU);
	case STARTS_ROWS: return cos(share_along(o, at) * o->run / o->wave * TAU);
	case STARTS_GRID: return (cos((dx * o->heading.x + dy * o->heading.y) / o->wave * TAU) + cos((dy * o->heading.x - dx * o->heading.y) / o->wave * TAU)) / 2;
	default: return cos(hypot(dx, dy) / o->wave * TAU + cos((atan2(dy, dx) - o->turn) * 6) * 2.2);
	}
}

/* --- The field --- */

typedef struct {
	int columns, rows;
	double step_x, step_y;
	double *values; /* from about -1, between the ridges, to 1 along the middle of them */
} Field;

typedef struct {
	int columns, rows;
	double *sums, *spare, *half;
	const double *reach;
} Blur;

/* The sum of a line up to a place between two, the field going on past an end turned back, so ridges meet the picture's side
 * square on. */
static double up_to(const double *sums, int length, double at) {
	double back = at <= 0 ? -at : at >= length ? fmax(2.0 * length - at, 0) : at;
	int low = (int)fmin(floor(back), length - 1);
	double sum = sums[low] + (sums[low + 1] - sums[low]) * (back - low);
	return at <= 0 ? -sum : at >= length ? 2 * sums[length] - sum : sum;
}

/* The mean over any width round each place of a line costs two reads. */
static void blur_line(const Blur *b, const double *from, double *to, int start, int step, int length, double grown) {
	double *sums = b->sums, sum = 0;
	for (int i = 0; i < length; i++) {
		sums[i] = sum;
		sum += from[start + i * step];
	}
	sums[length] = sum;
	for (int i = 0; i < length; i++) {
		const int place = start + i * step;
		const double half = fmin(b->reach[place] * grown, length - 1), first = i + 0.5 - half, last = i + 0.5 + half;
		if (first > 0 && last < length) {
			/* As up_to() has it, written out: nearly every place is here, dozens of times. */
			const int low = (int)first, high = (int)last;
			to[place] = (sums[high] + (sums[high + 1] - sums[high]) * (last - high) - (sums[low] + (sums[low + 1] - sums[low]) * (first - low))) / (2 * half);
		} else to[place] = (up_to(sums, length, last) - up_to(sums, length, first)) / (2 * half);
	}
}

/* Two means of a width make one soft one. */
static void blur(const Blur *b, const double *from, double *to, double grown) {
	for (int pass = 0; pass < 2; pass++) {
		double *out = pass ? to : b->half;
		for (int r = 0; r < b->rows; r++) blur_line(b, pass ? b->half : from, b->spare, r * b->columns, 1, b->columns, grown);
		for (int c = 0; c < b->columns; c++) blur_line(b, b->spare, out, c, b->columns, b->rows, grown);
	}
}

static double read_between(const double *field, int columns, int rows, double x, double y) {
	const double cx = x < 0 ? 0 : x > columns - 1.001 ? columns - 1.001 : x, cy = y < 0 ? 0 : y > rows - 1.001 ? rows - 1.001 : y;
	const int c = (int)cx, r = (int)cy, i = r * columns + c;
	const double u = cx - c, v = cy - r;
	return (field[i] * (1 - u) + field[i + 1] * u) * (1 - v) + (field[i + columns] * (1 - u) + field[i + columns + 1] * u) * v;
}

/* What's close by, counting most what lies along a ridge's way. */
static void draw_along(double *near, double *led, const Vec *across, int columns, int rows, double drawn) {
	for (int r = 0; r < rows; r++) {
		for (int c = 0; c < columns; c++) {
			const int i = r * columns + c;
			double sum = near[i], weights = 1;
			for (int k = 1; k <= 4; k++) {
				const double weight = 1 - k * 0.17, dx = across[i].x * k, dy = across[i].y * k;
				sum += weight * (read_between(near, columns, rows, c + dx, r + dy) + read_between(near, columns, rows, c - dx, r - dy));
				weights += 2 * weight;
			}
			led[i] = sum / weights * drawn + near[i] * (1 - drawn);
		}
	}
	memcpy(near, led, (size_t)columns * rows * sizeof *near);
}

/* Turns each ridge's way to the nearest it may run: straight on, or round a set corner. */
static void keep_to_turns(const Wants *o, const double *near, const double *reach, Vec *across, int columns, int rows) {
	for (int r = 0; r < rows; r++) {
		for (int c = 0; c < columns; c++) {
			const int i = r * columns + c;
			const double right = near[c + 1 < columns ? i + 1 : i], left = near[c > 0 ? i - 1 : i];
			const double under = near[r + 1 < rows ? i + columns : i], over = near[r > 0 ? i - columns : i];
			const double way = atan2(under - over, right - left) + M_PI / 2, angle = o->turn + js_round((way - o->turn) / o->turns) * o->turns;
			across[i] = (Vec){cos(angle) * reach[i] * 0.95, sin(angle) * reach[i] * 0.95};
		}
	}
}

static Field field_of(Maker *m, const Wants *o) {
	const Turing *own = o->own;
	const double step = fmax(o->wave / 7, sqrt(o->w * o->h / 70000));
	Field field = {(int)fmax(js_round(o->w / step), 4), (int)fmax(js_round(o->h / step), 4), 0, 0, NULL};
	const int columns = field.columns, rows = field.rows, count = columns * rows;
	field.step_x = o->w / columns, field.step_y = o->h / rows;
#define SHEET() arena_alloc(m->arena, (size_t)count * sizeof(double))
	double *reach = SHEET(), *wanted = SHEET(), *now = SHEET(), *near = SHEET(), *far = SHEET(), *led = SHEET();
	const Blur b = {columns, rows, arena_alloc(m->arena, ((size_t)(columns > rows ? columns : rows) + 1) * sizeof(double)), SHEET(), SHEET(), reach};
#undef SHEET
	Vec *across = o->has_course || o->turns > 0 ? arena_alloc(m->arena, (size_t)count * sizeof *across) : NULL;
	Rng rng = rng_make(m->p->seed);
	bool is_led = false;
	for (int i = 0; i < count; i++) {
		const Vec at = {(i % columns + 0.5) * field.step_x, (i / columns + 0.5) * field.step_y};
		const double size = clamp(size_at(o, at), 0.25, 4) * o->wave, noise = rng_next(&rng) * 2 - 1;
		reach[i] = fmax(size / step * 0.187, 0.55);
		wanted[i] = (ink_at(o, at) - 0.5) * 4;
		now[i] = own->starts_from ? clamp(start_at(o, at) + noise * 0.12, -1, 1) : noise;
		if (!o->has_course) continue;
		const Vec way = course_at(o, at);
		across[i] = (Vec){way.x * size * 0.17 / field.step_x, way.y * size * 0.17 / field.step_y};
		is_led |= way.x != 0 || way.y != 0;
	}
	/* The last round counts for a part, so getting older is smooth. */
	const double rounds = 1.5 + (34 - 1.5) * pow(clamp(own->age, 0, 1), 1.6);
	for (int k = 0; k < rounds; k++) {
		const double share = fmin(rounds - k, 1);
		blur(&b, now, near, 1);
		if (o->turns > 0 && k > 5) {
			keep_to_turns(o, near, reach, across, columns, rows);
			draw_along(near, led, across, columns, rows, o->turns < 1.2 ? 0.55 : 0.75);
		} else if (is_led) draw_along(near, led, across, columns, rows, 1);
		blur(&b, now, far, 2);
		for (int i = 0; i < count; i++) {
			const double pull = 5.2 * (near[i] - far[i]) + wanted[i] * 0.55, next = pull / sqrt(1 + pull * pull);
			now[i] += (next - now[i]) * share;
		}
	}
	/* Read as how far a place is from the middle of its ridge, as strong everywhere. */
	blur(&b, now, near, 0.85);
	blur(&b, now, far, 2.4);
	field.values = now;
	for (int i = 0; i < count; i++) {
		now[i] = near[i] - far[i] * 0.55;
		led[i] = fabs(now[i]);
	}
	blur(&b, led, near, 5);
	for (int i = 0; i < count; i++) now[i] /= fmax(near[i] * 1.571, 0.02);
	return field;
}

static double cubic(double a, double b, double c, double d, double t) {
	return b + 0.5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
}

/* The field anywhere, as it runs smoothly between the grid's places. */
static double height_at(const Field *f, Vec at) {
	const double cx = clamp(at.x / f->step_x - 0.5, 0, f->columns - 1), cy = clamp(at.y / f->step_y - 0.5, 0, f->rows - 1);
	const int c = (int)fmin(floor(cx), f->columns - 2), r = (int)fmin(floor(cy), f->rows - 2);
	const int before = c > 0 ? c - 1 : 0, after = c + 2 < f->columns ? c + 2 : f->columns - 1;
	double rows[4];
	for (int i = 0; i < 4; i++) {
		const double *line = &f->values[(int)clamp(r - 1 + i, 0, f->rows - 1) * f->columns];
		rows[i] = cubic(line[before], line[c], line[c + 1], line[after], cx - c);
	}
	return cubic(rows[0], rows[1], rows[2], rows[3], cy - r);
}

/* The height a ridge is cut at for so much ink: none at all with none, everything with all of it. In between, spots and holes
 * stay as large as they grew for longer than stripes would. */
static double level_for(double ink) {
	if (ink < 0.02 || ink > 0.98) return ink < 0.5 ? 2 : -2;
	double from = ink - 0.5;
	return cos(M_PI * (0.5 + from * (0.55 + 1.6 * from * from)));
}

/* --- What's drawn of it --- */

typedef struct {
	Vec *spots;
	int n;
	double area;
	Vec least, most;
	int depth, parent, at, color; /* how many others it lies in, and the one straight round it */
} Loop;

typedef struct {
	Maker *m;
	Wants wants;
	Field field;
	Noise where_to, how_far, torn, patches;
	double time, swayed, swell_wave, bleed, wear;
	int *islands; /* each place's by its first one, counted from 1; 0 for bare ground. Only where it's asked for */
	/* It's read closer than it was grown, so its outlines are smooth. */
	double step;
	int columns, rows;
	double *heights, *levels;
} Drawing;

/* Where a place is read: mirrored, and swayed round a circle. */
static Vec read_at(const Drawing *d, Vec at) {
	const Wants *o = &d->wants;
	if (o->own->mirror & MIRROR_SIDES && at.x > o->middle.x) at.x = 2 * o->middle.x - at.x;
	if (o->own->mirror & MIRROR_ENDS && at.y > o->middle.y) at.y = 2 * o->middle.y - at.y;
	if (d->swayed == 0) return at;
	const double angle = (noise_at(&d->where_to, at.x, at.y) * 3 + d->time) * TAU, far = d->swayed * noise_at(&d->how_far, at.x, at.y);
	return (Vec){at.x + cos(angle) * far, at.y + sin(angle) * far};
}

static double ink_now(const Drawing *d, Vec at) {
	const Wants *o = &d->wants;
	const bool is_round = o->own->starts_from == STARTS_MIDDLE || o->own->starts_from == STARTS_STAR;
	const double run = is_round ? hypot(at.x - o->middle.x, at.y - o->middle.y) : share_along(o, at) * o->run;
	const double wash = sin((run / d->swell_wave - d->time) * TAU) * o->own->swell * 0.24;
	const double worn = d->wear == 0 ? 0 : fmax(noise_at(&d->torn, at.x, at.y) - 0.62 + d->wear * 0.12, 0) * d->wear * 3.2;
	return clamp(ink_at(o, at) + d->bleed + wash - worn, 0, 1);
}

static void find_islands(Drawing *d) {
	const Field *f = &d->field;
	const int count = f->columns * f->rows;
	int *next = arena_alloc(d->m->arena, (size_t)count * sizeof *next), waiting = 0;
	d->islands = arena_alloc(d->m->arena, (size_t)count * sizeof *d->islands);
	for (int i = 0; i < count; i++) {
		const Vec at = {(i % f->columns + 0.5) * f->step_x, (i / f->columns + 0.5) * f->step_y};
		d->islands[i] = f->values[i] > level_for(ink_at(&d->wants, at)) ? -1 : 0;
	}
	for (int first = 0; first < count; first++) {
		if (d->islands[first] != -1) continue;
		d->islands[next[waiting++] = first] = first + 1;
		while (waiting > 0) {
			const int i = next[--waiting], c = i % f->columns;
			const int around[4] = {c > 0 ? i - 1 : i, c < f->columns - 1 ? i + 1 : i, i >= f->columns ? i - f->columns : i,
				i < count - f->columns ? i + f->columns : i};
			for (int k = 0; k < 4; k++)
				if (d->islands[around[k]] == -1) d->islands[next[waiting++] = around[k]] = first + 1;
		}
	}
}

/* The colour of the island that some places lie on or just beside, as it lay before anything moved. */
static int color_of_island(const Drawing *d, const Vec *spots, int count) {
	static const int8_t AROUND[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
	const Field *f = &d->field;
	const int marks = mark_count(d->m->p);
	for (int i = 0; i < count; i++) {
		const Vec at = read_at(d, spots[i]);
		const int c = (int)clamp(floor(at.x / f->step_x), 0, f->columns - 1), r = (int)clamp(floor(at.y / f->step_y), 0, f->rows - 1);
		for (int k = 0; k < 5; k++) {
			const int nc = (int)clamp(c + AROUND[k][0], 0, f->columns - 1), nr = (int)clamp(r + AROUND[k][1], 0, f->rows - 1);
			const int island = d->islands[nr * f->columns + nc] - 1;
			if (island < 0) continue;
			const int x = island % f->columns, y = island / f->columns;
			if (d->wants.own->coloring == TINTED_ISLANDS) return (int)(throw_at(x, y, d->m->p->seed) * marks);
			return (int)clamp(floor((noise_at(&d->patches, x * f->step_x, y * f->step_y) - 0.22) * 1.8 * marks), 0, marks - 1);
		}
	}
	return 0;
}

static bool on_side(const Maker *m, Vec at) {
	return fabs(at.x) < 1e-7 || fabs(at.x - m->w) < 1e-7 || fabs(at.y) < 1e-7 || fabs(at.y - m->h) < 1e-7;
}

static int larger_first(const void *a, const void *b) {
	const Loop *one = a, *other = b;
	return one->area > other->area ? -1 : one->area < other->area ? 1 : one->at - other->at;
}

/* An outline with the grid's small steps taken out of it; what's at the picture's side stays where it is. */
static void even_out(const Maker *m, Contour *line, Vec *spare) {
	for (int pass = 0; pass < 4; pass++) {
		memcpy(spare, line->spots, (size_t)line->n * sizeof *spare);
		for (int i = 0; i < line->n; i++) {
			const Vec at = spare[i], before = spare[(i + line->n - 1) % line->n], after = spare[(i + 1) % line->n];
			if (!on_side(m, at)) line->spots[i] = (Vec){(before.x + 2 * at.x + after.x) / 4, (before.y + 2 * at.y + after.y) / 4};
		}
	}
}

/* The outlines of the ink, or of a layer so far in from its side towards the middle of each ridge: the largest first, each knowing
 * which it lies in. */
static Loop *loops_at(const Drawing *d, double share, int *count) {
	Maker *m = d->m;
	const int wide = d->columns + 3, all = wide * (d->rows + 3);
	double *values = arena_alloc(m->arena, (size_t)all * sizeof *values);
	/* One place past each side of the box is bare ground, which closes every outline right along the side. */
	for (int i = 0; i < all; i++) {
		const int c = i % wide, r = i / wide;
		const bool is_out = c < 1 || r < 1 || c > d->columns + 1 || r > d->rows + 1;
		values[i] = is_out ? -1 : d->heights[i] - (d->levels[i] + (1 - d->levels[i]) * (1 - share));
	}
	int found, n = 0, longest = 0;
	Contour *lines = box_contours(m->arena, values, d->columns + 2, d->rows + 2, m->w, m->h, 0, &found);
	Loop *loops = arena_alloc(m->arena, ((size_t)found + 1) * sizeof *loops);
	for (int i = 0; i < found; i++) longest = lines[i].n > longest ? lines[i].n : longest;
	Vec *spare = arena_alloc(m->arena, ((size_t)longest + 1) * sizeof *spare);
	for (int i = 0; i < found; i++) {
		Contour *line = &lines[i];
		if (!line->closed || !(poly_area((Poly){line->spots, line->n}) > d->step * d->step * 1.5)) continue;
		even_out(m, line, spare);
		line->n = line_simplify(m->arena, line->spots, line->n, d->step * 0.05);
		if (line->n < 3) continue;
		Loop one = {line->spots, line->n, poly_area((Poly){line->spots, line->n}), {INFINITY, INFINITY}, {-INFINITY, -INFINITY}, 0, -1, i, 0};
		for (int k = 0; k < one.n; k++) {
			one.least = (Vec){fmin(one.least.x, one.spots[k].x), fmin(one.least.y, one.spots[k].y)};
			one.most = (Vec){fmax(one.most.x, one.spots[k].x), fmax(one.most.y, one.spots[k].y)};
		}
		loops[n++] = one;
	}
	qsort(loops, (size_t)n, sizeof *loops, larger_first);
	for (int i = 0; i < n; i++) {
		const Vec at = loops[i].spots[0];
		/* The smallest round it, which is the last: they're in order. */
		for (int k = i - 1; k >= 0; k--) {
			const Loop *round = &loops[k];
			if (at.x <= round->least.x || at.x >= round->most.x || at.y <= round->least.y || at.y >= round->most.y ||
				!contour_holds(&(Contour){round->spots, round->n, true}, at)) continue;
			loops[i].parent = k, loops[i].depth = round->depth + 1;
			break;
		}
	}
	*count = n;
	return loops;
}

/* The colours along the pattern's angle, over what's drawn in them. */
static const Paint *paint_across(const Drawing *d, Vec least, Vec most) {
	const Pattern *p = d->m->p;
	const Wants *o = &d->wants;
	const int marks = mark_count(p);
	Paint *paint = arena_alloc(d->m->arena, sizeof *paint);
	Stop *stops = arena_alloc(d->m->arena, (size_t)marks * sizeof *stops);
	for (int i = 0; i < marks; i++) stops[i] = (Stop){(double)i / (marks - 1), mark_colors(p)[i]};
	Vec ends[2];
	for (int i = 0; i < 2; i++)
		ends[i] = (Vec){least.x + (most.x - least.x) * (0.5 + o->heading.x * (i - 0.5) * o->run / o->w),
			least.y + (most.y - least.y) * (0.5 + o->heading.y * (i - 0.5) * o->run / o->h)};
	*paint = (Paint){.from = ends[0], .to = ends[1], .stops = stops, .count = marks};
	return paint;
}

/* What's left of outlines without the parts that run along the picture's sides. */
static Polys lines_off_sides(Maker *m, const Polys *outlines) {
	Polys lines = {0};
	for (int i = 0; i < outlines->n; i++) {
		const Poly one = outlines->v[i];
		Path path = {0};
		for (int k = 0; k < one.n; k++) {
			const Vec a = one.p[k], b = one.p[(k + 1) % one.n];
			const bool is_hidden = on_side(m, a) && on_side(m, b);
			if (!is_hidden) {
				if (!path.n) path_add(m, &path, a);
				path_add(m, &path, b);
			}
			if (path.n && (is_hidden || k == one.n - 1)) {
				polys_add(m->arena, &lines, path.p, path.n);
				path = (Path){0};
			}
		}
	}
	return lines;
}

/* Those of some loops that have a colour, or all of them if that's below 0. */
static void add_loops(const Drawing *d, const Loop *loops, int count, int only, Rgba color, bool is_across, bool is_ink) {
	Maker *m = d->m;
	Polys drawn = {0};
	Vec least = {INFINITY, INFINITY}, most = {-INFINITY, -INFINITY};
	for (int i = 0; i < count; i++) {
		const Loop *loop = &loops[i];
		if (only >= 0 && loop->color != only) continue;
		Path path = {0};
		for (int k = 0; k < loop->n; k++) {
			const Vec a = loop->spots[k], b = loop->spots[(k + 1) % loop->n];
			const bool from_side = on_side(m, a), to_side = on_side(m, b);
			Vec out, into;
			line_handles(loop->spots, loop->n, true, k, &out, &into);
			/* Along the picture's side an outline is straight. */
			if (from_side) out = a;
			if (to_side) into = b;
			if (from_side && to_side) path_add(m, &path, a);
			else path_curve(m, &path, a, out, into, b);
			/* As far as Linjal takes a shape to reach. */
			const Vec reached[3] = {a, {a.x + (out.x - a.x) / 1.5, a.y + (out.y - a.y) / 1.5}, {b.x + (into.x - b.x) / 1.5, b.y + (into.y - b.y) / 1.5}};
			for (int e = 0; e < 3; e++) {
				least = (Vec){fmin(least.x, reached[e].x), fmin(least.y, reached[e].y)};
				most = (Vec){fmax(most.x, reached[e].x), fmax(most.y, reached[e].y)};
			}
		}
		/* What lies in an odd number of others is a hole. */
		if (loop->depth % 2 != (poly_signed_area((Poly){path.p, path.n}) < 0))
			for (int a = 0, b = path.n - 1; a < b; a++, b--) {
				Vec kept = path.p[a];
				path.p[a] = path.p[b];
				path.p[b] = kept;
			}
		polys_add(m->arena, &drawn, path.p, path.n);
	}
	if (!drawn.n) return;
	const Pattern *p = m->p;
	const Polys lines = lines_off_sides(m, &drawn);
	const Paint *paint = is_across ? paint_across(d, least, most) : NULL;
	if (d->wants.own->drawn_as == INK_LINES) {
		add_lines(m, lines, T_OPEN, own_line(p, color), p->line_width)->paint = p->finish.has_line_color ? NULL : paint;
		return;
	}
	const Rgba black = {0, 0, 0, 255};
	const enum Side side = p->has_lines ? p->finish.side : S_CENTER;
	const Rgba edge = own_line(p, color_mix(p->colors[0], black, 0.55));
	if (side == S_OUTSIDE) add_lines(m, lines, T_OPEN, edge, p->line_width)->width *= 2;
	Item *item = add_item(m, I_FILL, color);
	item->shape = drawn, item->paint = paint;
	/* To one side of its edge the ink keeps a line of its own as well, as in Linjal. */
	if (side != S_CENTER && is_ink) add_lines(m, lines, T_OPEN, own_line(p, color_mix(mark_colors(p)[0], black, 0.35)), p->line_width);
	if (!p->has_lines || side == S_OUTSIDE) return;
	Item *line = add_lines(m, lines, T_OPEN, edge, p->line_width);
	if (side == S_CENTER) return;
	Polys *within = arena_alloc(m->arena, sizeof *within);
	*within = drawn;
	line->width *= 2, line->within = within;
}

/* The ink as dots, larger the deeper in it they are. Rows lie closer than dots in a row, each half a step along. */
static void add_dots(const Drawing *d) {
	enum { SIZES = 7 };
	const double tall = sqrt(3) / 2;
	Maker *m = d->m;
	const Pattern *p = m->p;
	const Wants *o = &d->wants;
	const int coloring = o->own->coloring;
	const bool is_ramp = coloring == TINTED_ACROSS || coloring == TINTED_LAYERS;
	const int tones = is_ramp ? 6 : mark_count(p);
	const double gap = fmax(o->wave * 0.46 * o->own->dot_gap, sqrt(o->w * o->h / 24000)), reach = hypot(o->w, o->h) / 2 + gap, past = gap * 0.5;
	const int across = (int)ceil(reach / gap), down = (int)ceil(reach / (gap * tall));
	Path *lots = arena_alloc(m->arena, (size_t)tones * SIZES * sizeof *lots);
	for (int r = -down; r <= down; r++) {
		for (int c = -across; c <= across; c++) {
			const double u = (c + (r % 2 == 0 ? 0 : 0.5)) * gap, v = r * gap * tall;
			const Vec spot = {o->middle.x + u * o->heading.x - v * o->heading.y, o->middle.y + u * o->heading.y + v * o->heading.x};
			if (spot.x < -past || spot.x > o->w + past || spot.y < -past || spot.y > o->h + past) continue;
			const Vec read = read_at(d, spot);
			/* From 0 at the ink's side to 1; below 0 on bare ground. */
			const double level = level_for(ink_now(d, read)), depth = (height_at(&d->field, read) - level) / fmax(1 - level, 0.05);
			const int size = (int)ceil(clamp(depth * 1.5, 0, 1) * SIZES) - 1;
			if (size < 0) continue;
			const int tone = is_ramp ? (int)(clamp(coloring == TINTED_ACROSS ? share_along(o, spot) : depth, 0, 0.999) * tones) : color_of_island(d, &spot, 1);
			path_add(m, &lots[tone * SIZES + size], spot);
		}
	}
	for (int i = 0; i < tones * SIZES; i++) {
		if (!lots[i].n) continue;
		Item *item = add_item(m, I_DOTS, is_ramp ? mark_ramp(p, i / SIZES / (tones - 1.0)) : mark_colors(p)[i / SIZES]);
		item->mark = M_CIRCLE;
		item->size = fmax(gap * 0.94 * (i % SIZES + 1) / SIZES, 0.5);
		item->spots = lots[i].p, item->spot_count = lots[i].n;
	}
}

void add_turing(Maker *m) {
	const Pattern *p = m->p;
	const Turing *own = &p->turing;
	const Look *look = &LOOKS[p->variant];
	Drawing drawing = {.m = m, .wants = wants_of(m)}, *d = &drawing;
	const Wants *o = &d->wants;
	d->field = field_of(m, o);
	d->time = p->finish.flow_shift - floor(p->finish.flow_shift);
	d->where_to = noise_make(m->arena, p->seed + 11.0, o->unit * 0.8, 0.2);
	d->how_far = noise_make(m->arena, p->seed + 12.0, o->unit * 0.6, 0.2);
	d->torn = noise_make(m->arena, p->seed + 13.0, o->wave * 0.9, 0.6);
	d->patches = noise_make(m->arena, p->seed + 17.0, o->unit * 0.45, 0.1);
	d->swayed = own->sway * o->wave * 0.55;
	d->swell_wave = own->swell_length * o->unit * 0.6;
	d->bleed = (OF(look->bleed) + own->bleed) * 0.5;
	d->wear = clamp(OF(look->wear) + own->wear, 0, 1.2);
	const bool by_island = own->coloring == TINTED_ISLANDS || own->coloring == TINTED_PATCHES;
	if (by_island) find_islands(d);
	add_backdrop(m);
	if (own->drawn_as == INK_DOTS) {
		add_dots(d);
		return;
	}
	d->step = fmax(o->wave / 9, sqrt(o->w * o->h / 150000));
	d->columns = (int)fmax(js_round(o->w / d->step), 4), d->rows = (int)fmax(js_round(o->h / d->step), 4);
	const int wide = d->columns + 3;
	const size_t room = (size_t)wide * (d->rows + 3) * sizeof(double);
	d->heights = arena_alloc(m->arena, room), d->levels = arena_alloc(m->arena, room);
	for (int r = 1; r <= d->rows + 1; r++) {
		for (int c = 1; c <= d->columns + 1; c++) {
			const Vec spot = read_at(d, (Vec){(c - 1.0) / d->columns * o->w, (r - 1.0) / d->rows * o->h});
			d->heights[r * wide + c] = height_at(&d->field, spot);
			d->levels[r * wide + c] = level_for(ink_now(d, spot));
		}
	}
	const int layers = own->layer_count > 0 ? (int)own->layer_count : look->layers > 0 ? (int)look->layers : 1, marks = mark_count(p);
	const double hollow = own->hollow > 0 ? own->hollow : OF(look->hollow);
	for (int k = 0; k <= layers; k++) {
		int count;
		if (k == layers && hollow <= 0) break;
		Loop *loops = loops_at(d, k == layers ? hollow : 1 - (double)k / layers, &count);
		if (k == layers || (own->drawn_as != INK_LINES && own->coloring != TINTED_LAYERS && k % 2 == 1)) {
			add_loops(d, loops, count, -1, p->colors[0], false, false);
		} else if (!by_island) {
			add_loops(d, loops, count, -1, mark_ramp(p, layers == 1 ? 0 : k / (layers - 1.0)), own->coloring == TINTED_ACROSS && marks > 1, true);
		} else {
			for (int i = 0; i < count; i++) loops[i].color = loops[i].depth % 2 ? loops[loops[i].parent].color : color_of_island(d, loops[i].spots, loops[i].n);
			for (int c = 0; c < marks; c++) add_loops(d, loops, count, c, mark_colors(p)[c], false, true);
		}
	}
}
