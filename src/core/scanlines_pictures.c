#include <string.h>

#include "icons.h"
#include "scanlines_parts.h"

/* What can be on the screen of Scanlines: a sun with bars through it, a moon, a turning globe, boxes of wire, a floor that
 * runs to a horizon. Linjal's patternScanlinePictures.ts and screenLight.ts. */

/* Pictures that are light all over their place, so what's behind them shows through; and those that their angle leans by
 * itself, rather than turning them whole. */
#define BIT(kind) (1u << (kind))
enum {
	SHOW_THROUGH = BIT(SHOWN_WAVES) | BIT(SHOWN_RAMP) | BIT(SHOWN_BARS) | BIT(SHOWN_SLASHES) | BIT(SHOWN_STARS) | BIT(SHOWN_TRACE) |
		BIT(SHOWN_FLOOR) | BIT(SHOWN_TUNNEL) | BIT(SHOWN_SPIRAL) | BIT(SHOWN_GRID),
	LEAN_THEMSELVES = BIT(SHOWN_BOXES) | BIT(SHOWN_SLASHES) | BIT(SHOWN_FLOOR) | BIT(SHOWN_HILLS) | BIT(SHOWN_TRACE) | BIT(SHOWN_STARS)
};

/* A picture in the middle of being laid. */
typedef struct Placed Placed;
typedef double LightAt(const Placed *p, double x, double y);
struct Placed {
	Arena *arena;
	float *const *light;
	int channels;
	const ScreenView *view;
	const ScreenPicture *picture;
	const double *shares;
	double turn; /* in whole turns, by its own pace */
	double seed;
	Vec middle;
	double wide, tall, c, s; /* how large it is, in rows, and how it leans */
	double least; /* how wide a line is at the least */
	bool is_over;
	double own[4]; /* what its light goes by */
};

/* Answers that tie by design are settled by more than a last digit. */
#define HAIR 1e-6

/* --- Light, a row at a time --- */

/* Covers a stretch of a row; `share` is how much of the row's height it's in. */
static void cover(const ScreenView *v, double from, double to, double share, int touched[2]) {
	double a = fmax(from / v->pixel, 0), b = fmin(to / v->pixel, v->pixels);
	if (!(b > a)) return;
	int first, last;
	if (v->is_fine) {
		first = (int)a, last = (int)fmin(floor(b), v->pixels - 1) + 1;
		for (int i = first; i < last; i++) v->covered[i] = (float)(v->covered[i] + (fmin(b, i + 1) - fmax(a, i)) * share);
	} else {
		/* Whole pixels: those whose middle it's over. */
		first = (int)ceil(a - 0.5 - HAIR), last = (int)ceil(b - 0.5 - HAIR);
		for (int i = first; i < last; i++) v->covered[i] = (float)(v->covered[i] + share);
	}
	if (first < touched[0]) touched[0] = first;
	if (last > touched[1]) touched[1] = last;
}

/* How much light is left at a height, for a picture that fades. */
static double fade_at(const Placed *p, double y) {
	double fade = p->picture->fade, down = held((y - p->middle.y) / p->tall + 0.5, 0, 1);
	return fade >= 0 ? 1 - fade * down : 1 + fade * (1 - down);
}

enum { LAY_OVER = 1, LAY_HIDING = 2 }; /* what it covers can't be seen; and there's no light of its own */

/* Lays what a row has covered into the light: `even` bright, or as `at` says. `own` is how much of each channel. */
static void lay_row(const Placed *p, int row, const int touched[2], int how, LightAt *at, double even, const double *own) {
	const ScreenView *v = p->view;
	const double strength = how & LAY_HIDING ? 0 : p->picture->strength, y = row + 0.5;
	const bool fades = p->picture->fade != 0;
	for (int i = touched[0]; i < touched[1]; i++) {
		double share = fmin(v->covered[i], 1);
		v->covered[i] = 0;
		if (share <= 0) continue;
		double bright = at ? at(p, (i + 0.5) * v->pixel, y) : even;
		if (fades) bright *= fade_at(p, y);
		bright = held(bright, 0, 1);
		for (int k = 0; k < p->channels; k++) {
			float *value = &p->light[k][(size_t)row * v->pixels + i];
			double part = p->shares[k] * (own ? own[k] : 1), was = *value;
			if (strength < 0) was *= 1 + strength * share * bright * part;
			else if (how & LAY_OVER) was = between(was, bright * strength * part, share);
			else was = fmax(was, bright * strength * part * share);
			*value = (float)was;
		}
	}
}

static int row_within(const ScreenView *v, double row) { return (int)held(row, 0, v->rows); }

/* The area that outlines enclose, a place inside two of them being outside. */
static void lay_area(const Placed *p, const Polys *loops, int how, LightAt *at, double even, const double *own) {
	const ScreenView *v = p->view;
	double from = INFINITY, to = -INFINITY;
	int corners = 0;
	for (int k = 0; k < loops->n; k++) {
		corners += loops->v[k].n;
		for (int i = 0; i < loops->v[k].n; i++) from = fmin(from, loops->v[k].p[i].y), to = fmax(to, loops->v[k].p[i].y);
	}
	double *crossings = arena_alloc(p->arena, (size_t)(corners + 1) * sizeof(double));
	const int looks = v->is_fine ? 3 : 1, end = row_within(v, ceil(to));
	for (int row = row_within(v, floor(from)); row < end; row++) {
		int touched[2] = {v->pixels, 0};
		for (int look = 0; look < looks; look++) {
			/* A corner right at the height that's looked at is on one side of it for both its edges. */
			const double y = row + (look + 0.5) / looks + HAIR;
			int n = 0;
			for (int k = 0; k < loops->n; k++) {
				Poly loop = loops->v[k];
				Vec a = loop.p[loop.n - 1];
				for (int i = 0; i < loop.n; i++) {
					Vec b = loop.p[i];
					if ((a.y <= y) != (b.y <= y)) {
						double x = a.x + (y - a.y) / (b.y - a.y) * (b.x - a.x);
						int place = n++;
						for (; place > 0 && crossings[place - 1] > x; place--) crossings[place] = crossings[place - 1];
						crossings[place] = x;
					}
					a = b;
				}
			}
			for (int i = 0; i + 1 < n; i += 2) cover(v, crossings[i], crossings[i + 1], 1.0 / looks, touched);
		}
		if (touched[1] > touched[0]) lay_row(p, row, touched, how, at, even, own);
	}
}

static Vec place(const Placed *p, double u, double v) {
	double x = u * p->wide, y = v * p->tall;
	return (Vec){p->middle.x + x * p->c - y * p->s, p->middle.y + x * p->s + y * p->c};
}

/* Where a place on the screen is in the picture, a share of its size from its middle. */
static Vec within(const Placed *p, double x, double y) {
	double dx = x - p->middle.x, dy = y - p->middle.y;
	return (Vec){(dx * p->c + dy * p->s) / p->wide, (dy * p->c - dx * p->s) / p->tall};
}

/* An area whose corners are on the screen already. */
static void lay_loop(const Placed *p, Vec *spots, int count, LightAt *at, double even) {
	Poly loop = {spots, count};
	lay_area(p, &(Polys){&loop, 1, 1}, p->is_over ? LAY_OVER : 0, at, even, NULL);
}

/* Hides what's behind an area, as a solid thing does. */
static void hide(const Placed *p, Vec *spots, int count) {
	Poly loop = {spots, count};
	if (p->picture->strength > 0 && !p->picture->adds_light) lay_area(p, &(Polys){&loop, 1, 1}, LAY_OVER | LAY_HIDING, NULL, 1, NULL);
}

/* A line one row high: on each row it passes, a level dash from where it comes in to where it goes out. */
static void lay_line(const Placed *p, Vec a, Vec b, double light) {
	const ScreenView *v = p->view;
	Vec top = a.y <= b.y ? a : b, foot = a.y <= b.y ? b : a;
	const double low = floor(top.y + HAIR), high = floor(foot.y + HAIR), half = fmax(p->least, v->pixel) / 2;
	const double slope = foot.y - top.y > HAIR ? (foot.x - top.x) / (foot.y - top.y) : 0;
	const int end = row_within(v, high + 1);
	for (int row = row_within(v, low); row < end; row++) {
		double one = top.x, other = foot.x;
		if (low != high) {
			one = top.x + (held(row, top.y, foot.y) - top.y) * slope;
			other = top.x + (held(row + 1, top.y, foot.y) - top.y) * slope;
		}
		double middle = (one + other) / 2, start = fmin(fmin(one, other), middle - half), stop = fmax(fmax(one, other), middle + half);
		if (!v->is_fine) {
			/* As many whole pixels wherever it lies in them, so a line is as thick all along it. */
			double count = fmax(js_round((stop - start) / v->pixel), 1);
			start = js_round((start + stop) / 2 / v->pixel - count / 2 + HAIR) * v->pixel;
			stop = start + count * v->pixel;
		}
		int touched[2] = {v->pixels, 0};
		cover(v, start, stop, 1, touched);
		if (touched[1] > touched[0]) lay_row(p, row, touched, 0, NULL, light, NULL);
	}
}

/* Lines from corner to corner, on round to the first where it's closed. */
static void lay_lines(const Placed *p, const Vec *spots, int count, bool closed, double light) {
	for (int i = closed ? 0 : 1; i < count; i++) lay_line(p, spots[(i + count - 1) % count], spots[i], light);
}

/* All of the screen, for what's told by its light alone. */
static void lay_field(const Placed *p, LightAt *at) {
	const ScreenView *v = p->view;
	for (int row = 0; row < v->rows; row++) {
		for (int i = 0; i < v->pixels; i++) v->covered[i] = 1;
		lay_row(p, row, (const int[]){0, v->pixels}, p->is_over ? LAY_OVER : 0, at, 1, NULL);
	}
}

/* --- What the pictures are made of --- */

enum { ROUND = 72, LONGEST = 240 }; /* the corners of a circle, and the most that any outline has */

static double smooth_step(double x, double from, double to) {
	double t = held((x - from) / (to - from), 0, 1);
	return t * t * (3 - 2 * t);
}

static int circle(const Placed *p, Vec out[ROUND]) {
	for (int i = 0; i < ROUND; i++) {
		double angle = (double)i / ROUND * TAU;
		out[i] = place(p, cos(angle) / 2, sin(angle) / 2);
	}
	return ROUND;
}

static void lay_circle(const Placed *p, LightAt *at) {
	Vec spots[ROUND];
	lay_loop(p, spots, circle(p, spots), at, 1);
}

/* An outline, or two one in the other, that turns about its upright middle: it catches the light as it faces us. */
static void lay_flat(const Placed *p, const Polys *loops) {
	double facing = cos(p->turn * TAU), lit = between(0.62, 1, fmax(fabs(facing), 0.03));
	if (fabs(facing) < 0.03) facing = 0.03;
	for (int k = 0; k < loops->n; k++)
		for (int i = 0; i < loops->v[k].n; i++) loops->v[k].p[i] = place(p, loops->v[k].p[i].x * facing, loops->v[k].p[i].y);
	lay_area(p, loops, p->is_over ? LAY_OVER : 0, NULL, lit, NULL);
}

/* The outline of count corners, and the same again `inner` as large if there's to be a hole. */
static void lay_frame(const Placed *p, const Vec *corners, int count, double inner) {
	Polys loops = {0};
	Vec hole[ROUND];
	polys_add(p->arena, &loops, corners, count);
	for (int i = 0; i < count; i++) hole[i] = (Vec){corners[i].x * inner, corners[i].y * inner};
	if (inner >= 0.02) polys_add(p->arena, &loops, hole, count);
	lay_flat(p, &loops);
}

/* The outlines of a letter, as tall as 1 with its middle at 0. */
static Polys lettered(const Placed *p, char letter) {
	enum { PIECES = 5 };
	const char text[2] = {letter, 0};
	Glyphs *glyphs = arena_alloc(p->arena, sizeof *glyphs);
	Loops loops = letters_of(p->arena, glyphs, text, FONT_POSTER, 0);
	const double half = letters_width(text, FONT_POSTER, 0) / 2;
	Polys out = {0};
	for (int k = 0; k < loops.n; k++) {
		const Loop *loop = &loops.v[k];
		Vec *spots = arena_alloc(p->arena, (size_t)loop->n * PIECES * sizeof(Vec));
		int n = 0;
		for (int i = 0; i < loop->n; i++) {
			const Node *a = &loop->v[i], *b = &loop->v[(i + 1) % loop->n];
			const int pieces = a->has_out ? PIECES : 1;
			for (int j = 0; j < pieces; j++) {
				double t = (double)j / pieces, u = 1 - t, c1 = 3 * u * u * t, c2 = 3 * u * t * t, ends = u * u * u + c1, end = c2 + t * t * t;
				spots[n++] = (Vec){a->at.x * ends + a->out.x * c1 + b->at.x * end + b->into.x * c2 - half,
					a->at.y * ends + a->out.y * c1 + b->at.y * end + b->into.y * c2 + 0.5};
			}
		}
		polys_add(p->arena, &out, spots, n);
	}
	return out;
}

/* --- How bright they are --- */

static double sun_at(const Placed *p, double x, double y) {
	/* The bars start under its middle, close and thin, and come wider apart and thicker. */
	double down = (within(p, x, y).y + 0.06) / 0.56;
	if (down <= 0) return 1;
	return turned(p->picture->count * pow(down, 0.8) - p->turn, 1) < between(0.12, 0.72, down) * p->picture->thickness * 1.6 ? 0 : 1;
}

static double ball_at(const Placed *p, double x, double y) {
	Vec at = within(p, x, y);
	double depth = sqrt(fmax(1 - 4 * (at.x * at.x + at.y * at.y), 0));
	double lit = at.x * 2 * p->own[0] + at.y * 2 * p->own[1] + depth * p->own[2], dim = p->own[3];
	/* A thin edge of light on the far side, so it stands off the dark. */
	return fmax(dim + (1 - dim) * pow(fmax(lit, 0), 1.4), pow(1 - depth, 4) * 0.35);
}

static double spiral_at(const Placed *p, double x, double y) {
	Vec at = within(p, x, y);
	double out = hypot(at.x, at.y) * 2, arms = fmin(p->picture->count, 12), half = 1 - p->picture->thickness;
	double wound = atan2(at.y, at.x) / TAU * arms - sqrt(out) * 4 + p->turn * arms;
	return smooth_step(0.5 + 0.5 * cos(wound * TAU), half - 0.16, half + 0.16) * (1 - pow(out, 6));
}

static double hill_at(const Placed *p, double x, double y) {
	(void)x;
	return p->own[0] * (1 - smooth_step(y, p->own[1] - p->tall * 0.2, p->own[1] + p->tall * 0.7));
}

static double wave_at(const Placed *p, double x, double y) {
	Vec at = within(p, x, y);
	double u = at.x, phase = p->turn * TAU;
	double bent = 0.17 * sin(u * 5.1 + phase) + 0.1 * sin(u * 9.7 - phase + 1.7) + 0.05 * sin(u * 17.3 + phase * 2 + 4.1);
	return pow(0.5 + 0.5 * sin((at.y + bent) * p->picture->count * TAU * 0.5 + phase), between(6, 0.7, p->picture->thickness));
}

static double ramp_at(const Placed *p, double x, double y) {
	double turns = M_PI * p->picture->count;
	return pow(0.5 - 0.5 * cos((within(p, x, y).y + 0.5) * turns - p->turn * TAU), between(3, 0.5, p->picture->thickness));
}

/* --- The pictures that take more --- */

static void lay_moon(const Placed *p) {
	/* Lit from its right: thin at no thickness, whole at all of it, and through all its shapes as it turns. */
	enum { STEPS = 48 };
	double phase = between(0.06, 0.5, p->picture->thickness) + p->turn, inner = cos(phase * TAU), side = turned(phase, 1) < 0.5 ? 1 : -1;
	Vec round[ROUND], spots[2 * STEPS + 2];
	for (int i = 0; i <= STEPS; i++) {
		double angle = ((double)i / STEPS - 0.5) * (TAU / 2);
		spots[i] = place(p, side * cos(angle) / 2, sin(angle) / 2);
		spots[2 * STEPS + 1 - i] = place(p, side * inner * cos(angle) / 2, sin(angle) / 2);
	}
	hide(p, round, circle(p, round));
	lay_loop(p, spots, 2 * STEPS + 2, NULL, 1);
}

/* A line round a globe, from pole to pole or along with the equator, where it's on this side. */
static void lay_round(const Placed *p, double longitude, double latitude, bool upright) {
	const double lean_c = cos(0.38), lean_s = sin(0.38);
	const int steps = upright ? 24 : 48;
	Vec last = {0};
	double was = 0;
	for (int i = 0; i <= steps; i++) {
		if (upright) latitude = ((double)i / steps - 0.5) * (TAU / 2);
		else longitude = (double)i / steps * TAU;
		double x = cos(latitude) * sin(longitude), y = -sin(latitude), z = cos(latitude) * cos(longitude);
		Vec at = place(p, x / 2, (y * lean_c + z * lean_s) / 2);
		double deep = z * lean_c - y * lean_s, depth = fmin(was, deep);
		if (i && depth > 0) lay_line(p, last, at, between(0.55, 1, depth));
		last = at, was = deep;
	}
}

static void lay_globe(const Placed *p) {
	const int lines = (int)fmax(p->picture->count, 2);
	Vec rim[ROUND];
	circle(p, rim);
	hide(p, rim, ROUND);
	for (int i = 0; i < lines * 2; i++) lay_round(p, ((double)i / (lines * 2) + p->turn) * TAU, 0, true);
	for (int i = 1; i < lines; i++) lay_round(p, 0, ((double)i / lines - 0.5) * (TAU / 2), false);
	lay_lines(p, rim, ROUND, true, 1);
}

static void lay_tunnel(const Placed *p) {
	const int frames = (int)held(p->picture->count, 2, 24);
	const double twist = (p->picture->thickness - 0.5) * 60 * M_PI / 180;
	for (int i = 0; i < frames; i++) {
		double near = (i + turned(p->turn, 1)) / frames, reach = pow(near, 2.2), spun = twist * (1 - near) * 2;
		double c = cos(spun) * reach, s = sin(spun) * reach;
		if (reach * p->tall <= 1.5) continue;
		Vec corners[4];
		for (int k = 0; k < 4; k++) {
			double u = k == 1 || k == 2 ? 0.5 : -0.5, v = k > 1 ? 0.5 : -0.5;
			corners[k] = place(p, u * c - v * s, u * s + v * c);
		}
		/* Far off they come out of the dark, and at the front they go by. */
		lay_lines(p, corners, 4, true, smooth_step(near, 0, 0.3) * (1 - smooth_step(near, 0.9, 1)));
	}
}

/* A box on the ground: its middle and half its side in plots, and how tall it is. */
typedef struct {
	double x, z, half, height, order;
	bool is_full;
} Box;
enum { MOST_BOXES = 49 };

/* Puts them in order, those that tie as they were. */
static void sort_boxes(Box *boxes, int count) {
	for (int i = 1; i < count; i++) {
		Box box = boxes[i];
		int at = i;
		for (; at > 0 && boxes[at - 1].order > box.order; at--) boxes[at] = boxes[at - 1];
		boxes[at] = box;
	}
}

static void lay_box(const Placed *p, const Box *box, double c, double s, double side, double foot_of, double up) {
	Vec top[4], foot[4];
	int nearest = 0;
	for (int i = 0; i < 4; i++) {
		double x = box->x + (i == 1 || i == 2 ? 1 : -1) * box->half, z = box->z + (i > 1 ? 1 : -1) * box->half;
		foot[i] = (Vec){p->middle.x + (x * c - z * s) * side, foot_of + (x * s + z * c) * side * 0.42};
		top[i] = (Vec){foot[i].x, foot[i].y - up};
		if (foot[i].y > foot[nearest].y) nearest = i;
	}
	const int left = (nearest + 1) % 4, right = (nearest + 3) % 4;
	Vec faces[3][4] = {{top[0], top[1], top[2], top[3]}, {top[left], top[nearest], foot[nearest], foot[left]},
		{top[right], top[nearest], foot[nearest], foot[right]}};
	for (int i = 0; i < 3; i++) {
		if (box->is_full) lay_loop(p, faces[i], 4, NULL, (const double[]){1, 0.62, 0.34}[i]);
		else hide(p, faces[i], 4);
	}
	if (box->is_full) return;
	lay_lines(p, top, 4, true, 1);
	lay_line(p, top[left], foot[left], 1);
	lay_line(p, top[nearest], foot[nearest], 1);
	lay_line(p, top[right], foot[right], 1);
	lay_line(p, foot[left], foot[nearest], 1);
	lay_line(p, foot[nearest], foot[right], 1);
}

static void lay_boxes(const Placed *p) {
	const int count = (int)p->picture->count, across = (int)ceil(sqrt(count));
	const bool alone = count == 1;
	/* A quarter of a turn and a box is the same again; a town of them goes all the way round. */
	const double angle = p->picture->angle * M_PI / 180 + p->turn * (alone ? TAU / 4 : TAU), c = cos(angle), s = sin(angle);
	Box boxes[MOST_BOXES] = {{.half = 0.36, .height = 1}};
	if (!alone) {
		/* On the plots of a square, the tallest of them towards its middle. */
		Rng rng = rng_make(p->seed);
		for (int i = 0; i < across * across; i++) {
			Box *box = &boxes[i];
			box->x = i % across - (across - 1) / 2.0, box->z = i / across - (across - 1) / 2.0;
			double out = hypot(box->x, box->z) / fmax(across * 0.7, 1);
			box->half = between(0.24, 0.42, rng_next(&rng)) * between(0.8, 1.2, p->picture->thickness);
			box->height = held(between(1.05, 0.12, out) * between(0.4, 1.1, rng_next(&rng)), 0.07, 1);
			box->is_full = rng_next(&rng) < 0.24;
			box->order = out + rng_next(&rng) * 0.3;
		}
		sort_boxes(boxes, across * across);
	}
	for (int i = 0; i < count; i++) boxes[i].order = boxes[i].x * s + boxes[i].z * c;
	sort_boxes(boxes, count);
	const double side = alone ? p->tall * 0.72 : p->wide / fmax(across * 1.42, 2), foot = p->middle.y + p->tall * (alone ? 0.23 : 0.24);
	for (int i = 0; i < count; i++) lay_box(p, &boxes[i], c, s, side, foot, alone ? p->tall * 0.46 : p->tall * 0.72 * boxes[i].height);
}

static void lay_clock(const Placed *p) {
	const int hour = (int)p->picture->hour, minute = (int)p->picture->minute;
	const int digits[4] = {hour / 10, hour % 10, minute / 10, minute % 10};
	for (int i = 0; i < 4; i++) {
		double out = (i - 1.5) * 0.62 + (i < 2 ? -0.1 : 0.1);
		Polys loops = lettered(p, (char)('0' + digits[i]));
		for (int k = 0; k < loops.n; k++)
			for (int j = 0; j < loops.v[k].n; j++) loops.v[k].p[j] = place(p, loops.v[k].p[j].x + out, loops.v[k].p[j].y);
		lay_area(p, &loops, p->is_over ? LAY_OVER : 0, NULL, 1, NULL);
	}
	/* Its colon goes on and off as time passes. */
	if (turned(p->turn * 8, 1) >= 0.5) return;
	for (int i = 0; i < 2; i++) {
		const double u = 0.065, v = 0.075, down = i ? 0.17 : -0.17;
		Vec dot[4] = {place(p, -u, down - v), place(p, u, down - v), place(p, u, down + v), place(p, -u, down + v)};
		lay_loop(p, dot, 4, NULL, 1);
	}
}

static void lay_grid(const Placed *p) {
	const int lines = (int)p->picture->count, wide = (int)fmax(js_round(lines * p->picture->stretch), 1);
	for (int i = 0; i <= wide; i++) {
		double u = (i + turned(p->turn, 1)) / wide - 0.5;
		if (u <= 0.5) lay_line(p, place(p, u, -0.5), place(p, u, 0.5), 1);
	}
	for (int i = 0; i <= lines; i++) {
		double v = (double)i / lines - 0.5;
		lay_line(p, place(p, -0.5, v), place(p, 0.5, v), 1);
	}
}

static void lay_floor(const Placed *p) {
	const ScreenView *v = p->view;
	const double horizon = p->middle.y, deep = v->rows - horizon;
	if (deep < 1) return;
	const int lines = (int)fmax(p->picture->count, 2), reach = (int)ceil(lines * 0.9);
	/* What has sunk below the horizon is behind it. */
	hide(p, (Vec[]){{0, horizon}, {v->width, horizon}, {v->width, v->rows + 1}, {0, v->rows + 1}}, 4);
	lay_line(p, (Vec){0, horizon}, (Vec){v->width, horizon}, 1);
	for (int i = 0; i < lines; i++) {
		/* Evenly far apart on the ground, so closer and closer towards the horizon. */
		double near = (i + turned(p->turn, 1) + 0.02) / lines;
		double y = horizon + deep * 1.02 * (0.16 / (1.16 - near) - 0.16 / 1.16) * 1.16;
		lay_line(p, (Vec){0, y}, (Vec){v->width, y}, between(0.4, 1, near));
	}
	for (int i = -reach; i <= reach; i++) {
		double out = i * (p->wide / lines * 2);
		lay_line(p, (Vec){p->middle.x + out * 0.13, horizon}, (Vec){p->middle.x + out * 1.6, v->rows}, 1);
	}
}

static void lay_hills(Placed *p) {
	enum { WAVES = 6 };
	const ScreenView *v = p->view;
	Rng rng = rng_make(p->seed);
	const int ranges = (int)fmin(p->picture->count, 8), steps = (int)fmin(ceil(v->width * 1.5), LONGEST);
	for (int range = 0; range < ranges; range++) {
		const double near = ranges == 1 ? 1 : (double)range / (ranges - 1);
		double counts[WAVES], phases[WAVES];
		for (int i = 0; i < WAVES; i++) {
			counts[i] = i + 1 + floor(rng_next(&rng) * 2);
			phases[i] = rng_next(&rng) * TAU;
		}
		/* Nearer ranges go by more often, each a whole number of times. Moved across, it's another stretch of the same land. */
		const double shift = p->turn * (range + 1) * TAU, along = (0.5 - p->picture->x) * TAU;
		const double base = p->middle.y + p->tall * (0.36 * near - 0.05);
		Vec ridge[LONGEST + 3];
		for (int i = 0; i <= steps; i++) {
			double x = (double)i / steps * v->width, height = 0;
			for (int k = 0; k < WAVES; k++) height += sin((x / v->width * TAU + shift + along) * counts[k] + phases[k]) * (1 / (k + 1.3));
			ridge[i] = (Vec){x, base - (height * 0.16 + 0.12) * p->tall * between(1.1, 0.8, near)};
		}
		ridge[steps + 1] = (Vec){v->width, v->rows + 1};
		ridge[steps + 2] = (Vec){0, v->rows + 1};
		hide(p, ridge, steps + 3);
		p->own[0] = p->picture->thickness * between(0.75, 0.35, near), p->own[1] = base;
		lay_loop(p, ridge, steps + 3, hill_at, 1);
		lay_lines(p, ridge, steps + 1, false, between(0.6, 1, near));
	}
}

static void lay_trace(const Placed *p) {
	const ScreenView *v = p->view;
	const int steps = v->pixels < 60 ? 60 : v->pixels > 900 ? 900 : v->pixels;
	const double waves = p->picture->count;
	Vec last = {0};
	for (int i = 0; i <= steps; i++) {
		double x = (double)i / steps * v->width, u = (x - p->middle.x) / p->wide, far = u * 2.3;
		double wave = sin((u * waves - p->turn) * TAU) * 0.7 + sin((u * waves * 2.17 + p->turn * 2) * TAU + 1) * 0.3;
		Vec at = {x, p->middle.y - wave * exp(-(far * far)) * p->tall / 2};
		if (i) lay_line(p, last, at, 1);
		last = at;
	}
}

static void lay_bars(const Placed *p) {
	const int count = (int)fmin(p->picture->count, 16);
	const double wide = fmin(p->picture->thickness * 2, 1);
	double shares[3], *own = p->channels == 3 ? shares : arena_alloc(p->arena, (size_t)p->channels * sizeof(double));
	for (int i = 0; i < count; i++) {
		const double from = turned((double)i / count + p->turn, 1) - 0.5;
		/* White first and dark last, as they stand on a screen that's being set up. */
		const int bits = 7 - i * 8 / count;
		if (p->channels == 3) own[0] = bits >> 1 & 1, own[1] = bits >> 2, own[2] = bits & 1;
		else
			for (int k = 0; k < p->channels; k++) own[k] = bits / 7.0;
		const double pieces[2][2] = {{from, fmin(from + wide / count, 0.5)}, {-0.5, from + wide / count - 1}};
		for (int k = 0; k < 2; k++) {
			double a = pieces[k][0], b = pieces[k][1];
			if (!(b > a)) continue;
			Poly bar = {(Vec[]){place(p, a, -0.5), place(p, b, -0.5), place(p, b, 0.5), place(p, a, 0.5)}, 4};
			lay_area(p, &(Polys){&bar, 1, 1}, p->is_over ? LAY_OVER : 0, NULL, 1, own);
		}
	}
}

static void lay_slashes(const Placed *p) {
	const ScreenView *v = p->view;
	const int count = (int)p->picture->count, looks = v->is_fine ? 3 : 1;
	const double lean = tan(held(p->picture->angle, -80, 80) * M_PI / 180), step = p->wide / count;
	const int end = row_within(v, ceil(p->middle.y + p->tall / 2));
	for (int row = row_within(v, floor(p->middle.y - p->tall / 2)); row < end; row++) {
		int touched[2] = {v->pixels, 0};
		for (int look = 0; look < looks; look++) {
			double y = row + (look + 0.5) / looks, from = p->middle.x - p->wide / 2 + (p->middle.y - y) * lean;
			for (int i = 0; i <= count; i++) {
				double at = from + (i - 1 + turned(p->turn, 1)) * step;
				cover(v, fmax(at, from), fmin(at + step * between(0.06, 0.94, p->picture->thickness), from + p->wide), 1.0 / looks, touched);
			}
		}
		if (touched[1] > touched[0]) lay_row(p, row, touched, p->is_over ? LAY_OVER : 0, NULL, 1, NULL);
	}
}

static void lay_stars(const Placed *p) {
	const ScreenView *v = p->view;
	Rng rng = rng_make(p->seed);
	for (int i = 0, count = (int)p->picture->count * 12; i < count; i++) {
		double angle = rng_next(&rng) * TAU, start = rng_next(&rng), pace = rng_next(&rng) < 0.35 ? 2 : 1;
		double out = turned(start + p->turn * pace, 1), far = pow(out, 1.8) * 0.72, dx = cos(angle) * p->wide, dy = sin(angle) * p->tall;
		Vec at = {p->middle.x + dx * far, p->middle.y + dy * far};
		if (at.x < 0 || at.x > v->width || at.y < 0 || at.y >= v->rows) continue;
		double tail = pow(fmax(out - between(0.005, 0.09, p->picture->thickness), 0), 1.8) * 0.72;
		lay_line(p, (Vec){p->middle.x + dx * tail, p->middle.y + dy * tail}, at,
			smooth_step(out, 0.02, 0.5) * (1 - smooth_step(out, 0.94, 1)));
	}
}

static void lay_heart(const Placed *p) {
	Vec spots[ROUND];
	for (int i = 0; i < ROUND; i++) {
		double t = (double)i / ROUND * TAU, s = sin(t);
		double y = 13 * cos(t) - 5 * cos(2 * t) - 2 * cos(3 * t) - cos(4 * t);
		spots[i] = (Vec){16 * s * s * s / 33, -(y + 2.5) / 30};
	}
	lay_frame(p, spots, ROUND, 0);
}

static void lay_cross(const Placed *p) {
	Vec spots[12];
	const double arm = between(0.05, 0.3, p->picture->thickness) / 2;
	/* A quarter of it, and the same turned on round. */
	const Vec quarter[3] = {{-arm, -0.5}, {arm, -0.5}, {arm, -arm}};
	for (int i = 0; i < 12; i++) {
		Vec at = quarter[i % 3];
		for (int k = 0; k < i / 3; k++) at = (Vec){-at.y, at.x};
		spots[i] = at;
	}
	lay_frame(p, spots, 12, 0);
}

/* Corners round a middle, every other one pulled in where it's a star. */
static void lay_corners(const Placed *p, int count, double inner, double hole) {
	Vec spots[48] = {{0}};
	for (int i = 0; i < count; i++) {
		double angle = (double)i / count * TAU - TAU / 4, reach = (i % 2 ? inner : 1) / 2;
		spots[i] = (Vec){cos(angle) * reach, sin(angle) * reach};
	}
	lay_frame(p, spots, count, hole);
}

static void lay_ring(const Placed *p) {
	Vec spots[ROUND];
	outline_round(spots, (Vec){0, 0}, 0.5, ROUND, 0);
	lay_frame(p, spots, ROUND, between(0.94, 0.4, p->picture->thickness));
}

void lay_picture(Arena *arena, float *const *light, int channels, const ScreenView *view, const ScreenPicture *picture, Laying how) {
	const double across = view->high.x - view->low.x, down = view->high.y - view->low.y;
	const double lean = BIT(picture->kind) & LEAN_THEMSELVES ? 0 : picture->angle * M_PI / 180, thickness = picture->thickness;
	/* Fine lines are one row high however large the picture is; thick ones are a row or more. */
	const double line = between(0.5, 1.7, thickness), tall = picture->size * fmin(across, down);
	Placed p = {.arena = arena, .light = light, .channels = channels, .view = view, .picture = picture, .shares = how.shares,
		.turn = how.turn * picture->pace, .seed = how.seed,
		.middle = {view->low.x + (picture->x + how.offset.x) * across, view->low.y + (picture->y + how.offset.y) * down},
		.wide = tall * picture->stretch, .tall = tall, .c = cos(lean), .s = sin(lean),
		.least = fmax(view->is_fine ? 0.85 * line : line, view->pixel),
		.is_over = !(BIT(picture->kind) & SHOW_THROUGH) && !picture->adds_light};
	switch (picture->kind) {
	case SHOWN_SUN: lay_circle(&p, sun_at); break;
	case SHOWN_MOON: lay_moon(&p); break;
	case SHOWN_BALL: {
		const double around = p.turn * TAU - 0.9;
		p.own[0] = cos(around) * 0.7, p.own[1] = -0.52;
		p.own[2] = sqrt(fmax(1 - p.own[0] * p.own[0] - p.own[1] * p.own[1], 0)), p.own[3] = between(0.02, 0.3, thickness);
		lay_circle(&p, ball_at);
		break;
	}
	case SHOWN_RING: lay_ring(&p); break;
	case SHOWN_GLOBE: lay_globe(&p); break;
	case SHOWN_CROSS: lay_cross(&p); break;
	case SHOWN_POLYGON: lay_corners(&p, (int)held(picture->count, 3, 12), 1, 1 - thickness); break;
	case SHOWN_STAR: lay_corners(&p, (int)held(picture->count, 3, 24) * 2, between(0.12, 0.8, thickness), 0); break;
	case SHOWN_HEART: lay_heart(&p); break;
	case SHOWN_LETTER: {
		const Polys loops = lettered(&p, picture->letter);
		lay_flat(&p, &loops);
		break;
	}
	case SHOWN_SPIRAL: lay_circle(&p, spiral_at); break;
	case SHOWN_TUNNEL: lay_tunnel(&p); break;
	case SHOWN_BOXES: lay_boxes(&p); break;
	case SHOWN_FLOOR: lay_floor(&p); break;
	case SHOWN_HILLS: lay_hills(&p); break;
	case SHOWN_TRACE: lay_trace(&p); break;
	case SHOWN_WAVES: lay_field(&p, wave_at); break;
	case SHOWN_RAMP: lay_field(&p, ramp_at); break;
	case SHOWN_BARS: lay_bars(&p); break;
	case SHOWN_SLASHES: lay_slashes(&p); break;
	case SHOWN_STARS: lay_stars(&p); break;
	case SHOWN_CLOCK: lay_clock(&p); break;
	default: lay_grid(&p);
	}
}
