#include <limits.h>
#include <string.h>

#include "engraving_parts.h"

/* How an engraving's lines are laid and cut: Linjal's patternEngravingLines.ts. Lines lie on a surface at even steps of a
 * coordinate of its own, which bunch together on the page where it turns away. So that they stay as far apart as asked, a line
 * belongs to a rank (every line, every other, every fourth ...), and where they come too close the lowest rank thins to
 * nothing and ends in a point, the rest taking on its ink. */

#define MOST_RANK 12    /* a line of it is there however close they come */
#define LEAST 0.02      /* below this a line is lifted off the paper, in shares of its spacing */
#define THINNEST 0.075  /* the least a line covers before it breaks up instead */

int rank_of(int line) {
	int rank = 0;
	if (line == 0) return MOST_RANK;
	while (rank < MOST_RANK && !(line & 1 << rank)) rank++;
	return rank;
}

double width_at(const Hatch *hatch, int line, double apart, double dark) {
	const double spacing = hatch->spacing, over = dark - hatch->starts_at;
	if (over <= 0) return 0;
	double crowding = log2(spacing / fmax(apart, 1e-6)), share = 1, period;
	if (crowding > 0) {
		const int rank = rank_of(line);
		const double lowest = floor(crowding), part = crowding - lowest;
		if (rank < lowest) return 0;
		const double left = 1 - smooth((part - 0.1) / 0.8);
		period = 2 * spacing * pow(2, -part) / (1 + left);
		share = rank == lowest ? left : 1;
	} else {
		period = fmin(apart, spacing * 1.5);
	}
	/* One that begins where it's all dark has nothing to begin over. */
	const double full = hatch->starts_at < 1 ? hatch->weight * (over / (1 - hatch->starts_at)) : 1;
	const double width = fmax(full, fmin(THINNEST, hatch->weight)) * period * share;
	return width < LEAST * spacing ? 0 : fmin(width, period * 0.9);
}

bool is_crowded_out(double spacing, int line, double apart) { return apart * (2 << rank_of(line)) <= spacing + HAIR; }

/* How much of its width a line has where it's broken up, `along` it in flicks. Each flick has a lightness of its own at
 * which it goes, spread evenly over the paper, and draws in to a dot before it does. */
static double flick_at(int line, double along, double whole, int flicks_round) {
	const double at = along + line * 0.618034 + HAIR, flick = floor(at);
	const double own = flicks_round > 0 ? flick - floor(flick / flicks_round) * flicks_round : flick;
	const double goes = own * 0.7548776662 + line * 0.569840291;
	const double half = (whole * 1.95 - (goes - floor(goes)) * 0.95) * 0.7;
	return half <= 0 ? 0 : smooth((half - fabs(at - flick - 0.5)) / 0.2);
}

bool span_within(const double limits[2][4], double *from, double *to) {
	*from = -INFINITY, *to = INFINITY;
	for (int i = 0; i < 2; i++) {
		const double start = limits[i][0], pace = limits[i][1], low = limits[i][2], high = limits[i][3];
		if (fabs(pace) < HAIR) {
			if (start < low - HAIR || start > high + HAIR) return false;
			continue;
		}
		const double a = (low - start) / pace, b = (high - start) / pace;
		*from = fmax(*from, fmin(a, b));
		*to = fmin(*to, fmax(a, b));
	}
	return *from <= *to;
}

/* --- Over a field --- */

void slopes_of(Arena *arena, const Field *field, const double *values, double **across, double **down) {
	const int columns = field->columns, rows = field->rows;
	*across = arena_alloc(arena, (size_t)field_count(field) * sizeof(double));
	*down = arena_alloc(arena, (size_t)field_count(field) * sizeof(double));
	for (int row = 0, k = 0; row < rows; row++) {
		const int up = row ? row - 1 : 0, low = row + 1 < rows ? row + 1 : row;
		for (int column = 0; column < columns; column++, k++) {
			const int left = column ? column - 1 : 0, right = column + 1 < columns ? column + 1 : column;
			(*across)[k] = as_float((values[row * columns + right] - values[row * columns + left]) / ((right - left) * field->step));
			(*down)[k] = as_float((values[low * columns + column] - values[up * columns + column]) / ((low - up) * field->step));
		}
	}
}

/* Where a line crosses a side of a square, and the two crossings beside it on the line. */
typedef struct {
	float x, y, width, along, whole;
	int line, before, after;
} Crossing;

/* Each side of a square holds the lines that cross it, but for those of ranks too low to show. */
typedef struct {
	int start, low;
	uint8_t rank;
} Side;

static int crossing_on(const Side *side, int line) {
	const int by = 1 << side->rank;
	if (line % by != 0) return -1;
	const int i = line / by - side->low;
	return i >= 0 && i < side[1].start - side->start ? side->start + i : -1;
}

static void link_to(Crossing *one, int other) {
	if (one->after < 0) one->after = other;
	else one->before = other;
}

static void walk(const Press *press, Crossing *spots, uint8_t *seen, int from, const Form *heap) {
	Plate *plate = press->plate;
	Cut *cut = new_cut(plate, spots[from].line);
	int last = -1, here = from;
	bool closes = false;
	for (;;) {
		const Crossing *spot = &spots[here];
		const double depth = heap && spot->width > 0 ? heap_front(heap, spot->x, spot->y) : 0;
		cut_add(plate, (Place){spot->x, spot->y, spot->width, depth, spot->along, spot->whole});
		if (closes) break;
		seen[here] = 1;
		const int next = spot->after == last ? spot->before : spot->after;
		last = here;
		here = next;
		if (here >= 0 && !seen[here]) continue;
		closes = here == from && cut->n > 2;
		if (!closes) break;
	}
	if (cut->n > 1) print_cut(press, cut);
}

void cut_field(const Press *press, const Field *field, const double *us, const double *darks, const double *alongs, const Form *heap) {
	const Hatch *hatch = press->hatch;
	const int columns = field->columns, rows = field->rows, count = columns * rows;
	if (is_spent(press->plate)) return;
	*press->plate->work += count * 10.0;
	Arena *arena = arena_new();
	double *across, *down, *steep = arena_alloc(arena, (size_t)count * sizeof(double));
	slopes_of(arena, field, us, &across, &down);
	for (int k = 0; k < count; k++) steep[k] = as_float(sqrt(across[k] * across[k] + down[k] * down[k]));
	Side *sides = arena_alloc(arena, ((size_t)count * 2 + 1) * sizeof(Side));
	int held = 0;
	for (int i = 0; i < count * 2; i++) {
		Side *side = &sides[i];
		const int a = i / 2, b = i % 2 ? a + columns : a + 1;
		side->start = held;
		if (i % 2 ? b >= count : b % columns == 0) continue;
		if (fmax(darks[a], darks[b]) <= hatch->starts_at) continue;
		const double low = fmin(us[a], us[b]), high = fmax(us[a], us[b]);
		side->rank = (uint8_t)clamp(floor(log2(hatch->spacing * ((steep[a] + steep[b]) / 2) + 1e-9)), 0, MOST_RANK);
		const int by = 1 << side->rank;
		side->low = (int)floor(low / by) + 1;
		const int last = (int)floor(high / by);
		if (last >= side->low) held += last - side->low + 1;
	}
	sides[count * 2].start = held;
	Crossing *spots = arena_alloc(arena, (size_t)(held + 1) * sizeof(Crossing));
	for (int i = 0; i < count * 2; i++) {
		const int a = i / 2, b = i % 2 ? a + columns : a + 1, by = 1 << sides[i].rank;
		for (int at = sides[i].start; at < sides[i + 1].start; at++) {
			const int line = (sides[i].low + at - sides[i].start) * by;
			const double t = (line - us[a]) / (us[b] - us[a]), dark = darks[a] + (darks[b] - darks[a]) * t;
			spots[at] = (Crossing){.x = (float)(field->min_x + (a % columns + (i % 2 ? 0 : t)) * field->step),
				.y = (float)(field->min_y + (a / columns + (i % 2 ? t : 0)) * field->step),
				.width = (float)width_at(hatch, line, 1 / (steep[a] + (steep[b] - steep[a]) * t + 1e-9), dark),
				.along = (float)(alongs[a] + (alongs[b] - alongs[a]) * t), .whole = (float)whole_at(hatch, dark),
				.line = line, .before = -1, .after = -1};
		}
	}
	for (int k = 0; k + columns < count; k++) {
		if ((k + 1) % columns == 0) continue;
		const int round[4] = {k * 2, (k + 1) * 2 + 1, (k + columns) * 2, k * 2 + 1};
		int low = INT_MAX, high = INT_MIN, rank = MOST_RANK;
		for (int i = 0; i < 4; i++) {
			const Side *side = &sides[round[i]];
			const int own = side[1].start - side->start, by = 1 << side->rank;
			if (!own) continue;
			if (side->low * by < low) low = side->low * by;
			if ((side->low + own - 1) * by > high) high = (side->low + own - 1) * by;
			if (side->rank < rank) rank = side->rank;
		}
		for (int line = low; line <= high; line += 1 << rank) {
			int found[4], there = 0;
			for (int i = 0; i < 4; i++) {
				found[there] = crossing_on(&sides[round[i]], line);
				there += found[there] >= 0;
			}
			for (int i = 0; i + 1 < there; i += 2) {
				link_to(&spots[found[i]], found[i + 1]);
				link_to(&spots[found[i + 1]], found[i]);
			}
		}
	}
	/* Walked from their ends first; what's left goes round. */
	uint8_t *seen = arena_alloc(arena, (size_t)held + 1);
	for (int i = 0; i < held; i++)
		if (!seen[i] && (spots[i].before < 0 || spots[i].after < 0)) walk(press, spots, seen, i, heap);
	for (int i = 0; i < held; i++)
		if (!seen[i]) walk(press, spots, seen, i, heap);
	arena_free(arena);
}

/* --- By hand --- */

static double noise_corner(uint32_t seed, int x, int y) {
	uint32_t h = ((uint32_t)x ^ seed) * 668265263u ^ ((uint32_t)y + 1274126177u) * 2246822519u;
	h = (h ^ h >> 13) * 1274126177u;
	h ^= h >> 16;
	return h / 2147483648.0 - 1;
}

static double eased(double t) { return t * t * t * (t * (t * 6 - 15) + 10); }

double soft_noise(uint32_t seed, double x, double y) {
	const int ix = (int)floor(x), iy = (int)floor(y);
	const double tx = eased(x - ix), a = noise_corner(seed, ix, iy), c = noise_corner(seed, ix, iy + 1);
	const double top = a + (noise_corner(seed, ix + 1, iy) - a) * tx;
	return top + (c + (noise_corner(seed, ix + 1, iy + 1) - c) * tx - top) * eased(y - iy);
}

/* As a hand cuts it: a little off its course and uneven in its pressure, but true at the page's edges, where it'd else
 * stop short. */
static void waver(const Plate *plate, Place *v, int count) {
	const double strength = plate->e->hand_strength, size = plate->size, fine = 1 / (size * 2.6), far = 1 / (size * 17);
	const uint32_t n1 = noise_seed(plate->seed + 71), n2 = noise_seed(plate->seed + 72);
	for (int i = 0; strength > 0 && i < count; i++) {
		const double x = v[i].x, y = v[i].y, a = soft_noise(n1, x * fine, y * fine), b = soft_noise(n2, x * fine, y * fine);
		const double inside = fmin(fmin(x, plate->w - x), fmin(y, plate->h - y)) / (size * 2);
		const double off = clamp(inside, 0, 1) * strength * size * 0.65;
		v[i].x += (a * 0.3 + soft_noise(n2, x * far, y * far) * 0.7) * off;
		v[i].y += (b * 0.3 + soft_noise(n1, x * far, y * far) * 0.7) * off;
		v[i].width *= 1 + (a - b) * 0.2 * strength;
	}
}

/* --- From a cut to few points --- */

#define FINE 0.28         /* how finely a line is walked where it's in flicks or thins before an edge, in line spacings */
#define LONGEST_EDGE 12   /* no line is longer than this from one point to the next, in line spacings */
#define LEAST_STEP 0.07   /* the shortest step a line takes: over less it could only double back on itself */
#define MOST_SWELL 0.8    /* the most a line swells or thins for each px it runs, so one that begins in nothing has a point */
#define MOST_TURN 0.55    /* a line has a point at least each time it has turned so far, */
#define TAPER_SLACK 0.18  /* or differs so much from an even taper */
#define COURSE_SLACK 0.2  /* how far a line may run off the course it was cut on, in px, */
#define WAY_OVER 0.7      /* and over how much it takes its way, in line spacings */
/* From how sharp a turn a corner is rounded and from how sharp a one wholly, as squares of sines, and the most one curve
 * turns, as a cosine. */
#define SHARP 0.06120871905481365
#define SHARPEST 0.31882112276166324
#define STRAIGHT_ENOUGH 0.9393727128473789

Cut *new_cut(Plate *plate, int line) {
	plate->cut.n = plate->cut.flicks_round = 0;
	plate->cut.line = line;
	return &plate->cut;
}

/* Room for one more: twice as much each time there's none left. */
void *with_room(Arena *arena, void *v, int count, int *room, size_t each) {
	if (count < *room) return v;
	void *grown = arena_alloc(arena, (size_t)(*room = *room ? *room * 2 : 256) * each);
	if (count) memcpy(grown, v, (size_t)count * each);
	return grown;
}

void cut_add(Plate *plate, Place place) {
	Cut *cut = &plate->cut;
	*plate->work += 25;
	cut->v = with_room(plate->arena, cut->v, cut->n, &cut->room, sizeof(Place));
	cut->v[cut->n++] = place;
}

static double between(const Place *a, const Place *b) { return hypot(a->x - b->x, a->y - b->y); }

/* Turns the sharp corners of a line into bends, as a burin goes round them: a thick line would fold over on their inner side. */
static void round_corners(Place *v, int count) {
	for (int turn = 0; turn < 3; turn++)
		for (int i = 1; i < count - 1; i++) {
			const double ax = v[i].x - v[i - 1].x, ay = v[i].y - v[i - 1].y, cx = v[i + 1].x - v[i].x, cy = v[i + 1].y - v[i].y;
			const double across = ax * cy - ay * cx, along = (ax * ax + ay * ay) * (cx * cx + cy * cy);
			const double sharp = ax * cx + ay * cy > 0 ? across * across / (along > 0 ? along : 1) : 1;
			if (sharp <= SHARP) continue;
			const double by = 0.25 * fmin((sharp - SHARP) / (SHARPEST - SHARP), 1);
			v[i].x += (cx - ax) * by;
			v[i].y += (cy - ay) * by;
		}
}

/* Leaves out places closer to the one before than `least`, but never the last: how many stay. */
static int kept_apart(Place *v, int count, double least) {
	int last = 0;
	for (int i = 1; i < count; i++) {
		if (between(&v[i], &v[last]) < least - HAIR) {
			if (i < count - 1 || last == 0) continue;
			last--; /* the end takes the place of the one it's too close to */
		}
		v[++last] = v[i];
	}
	return last + 1;
}

/* A line being laid in curves over the places it was cut at. */
typedef struct {
	Plate *plate;
	Ink *ink;
	const Place *v;
	const double *ons; /* how far along itself each is */
	int count, last;
	Vec way;
	double reach;
} Laying;

/* Which way it runs at a place, from as far before it as after. */
static Vec runs_at(const Laying *l, int i) {
	const double least = fmin(l->reach, fmin(l->ons[i], l->ons[l->count - 1] - l->ons[i])) + HAIR;
	int before = i ? i - 1 : 0, after = i + 1 < l->count ? i + 1 : i;
	while (before > 0 && l->ons[i] - l->ons[before - 1] <= least) before--;
	while (after < l->count - 1 && l->ons[after + 1] - l->ons[i] <= least) after++;
	const double dx = l->v[after].x - l->v[before].x, dy = l->v[after].y - l->v[before].y, far = sqrt(dx * dx + dy * dy);
	return far > 0 ? (Vec){dx / far, dy / far} : (Vec){0, 0};
}

/* Whether a curve from where it's laid to a later place passes all in between, in no sharp bend. */
static bool is_true(const Laying *l, int to, Vec there) {
	const Place *v = l->v;
	const int last = l->last;
	if (l->way.x * there.x + l->way.y * there.y < STRAIGHT_ENOUGH) return false;
	const double along = l->ons[to] - l->ons[last];
	const int by = to - last < 12 ? 1 : (to - last) / 6;
	for (int i = last + by; i < to; i += by) {
		const double t = (l->ons[i] - l->ons[last]) / along, u = 1 - t;
		const double a = u * u * (1 + 2 * t), b = u * u * t * along, c = t * t * (1 + 2 * u), d = t * t * u * along;
		const double x = v[last].x * a + l->way.x * b + v[to].x * c - there.x * d - v[i].x;
		const double y = v[last].y * a + l->way.y * b + v[to].y * c - there.y * d - v[i].y;
		if (x * x + y * y > COURSE_SLACK * COURSE_SLACK) return false;
	}
	return true;
}

static void add_knot(Plate *plate, Ink *ink, Knot knot) {
	ink->knots = with_room(plate->arena, ink->knots, ink->knot_count, &ink->knot_room, sizeof(Knot));
	*plate->work += 300; /* most of it in drawing it */
	ink->knots[ink->knot_count++] = knot;
}

static void lay_to(Laying *l, int to) {
	const Vec there = runs_at(l, to);
	if (to - l->last >= 2 && !is_true(l, to, there)) {
		const double middle = (l->ons[l->last] + l->ons[to]) / 2 - HAIR;
		int half = l->last + 1;
		while (half < to - 1 && l->ons[half] < middle) half++;
		lay_to(l, half);
		lay_to(l, to);
		return;
	}
	const double third = (l->ons[to] - l->ons[l->last]) / 3;
	l->ink->knots[l->ink->knot_count - 1].out = (Vec){l->way.x * third, l->way.y * third};
	add_knot(l->plate, l->ink, (Knot){{l->v[to].x, l->v[to].y}, {0, 0}, {-there.x * third, -there.y * third}, l->v[to].width});
	l->last = to;
	l->way = there;
}

/* The fewest of a line's points that keep its course and its taper. Its course is held to closely: which points stay changes
 * with its widths, so a line that only came near would shift under a light that moves. */
static void lay_thinned(const Press *press, Place *v, int count) {
	Plate *plate = press->plate;
	const double spacing = press->hatch->spacing;
	round_corners(v, count);
	count = kept_apart(v, count, spacing * LEAST_STEP);
	double *ons = plate->ons;
	int *kept = plate->kept, kept_count = 1, from = 0;
	ons[0] = 0;
	kept[0] = 0;
	for (int i = 1; i < count; i++) {
		const double dx = v[i].x - v[i - 1].x, dy = v[i].y - v[i - 1].y;
		ons[i] = ons[i - 1] + sqrt(dx * dx + dy * dy);
	}
	for (int i = 1; i < count; i++) v[i].width = fmin(v[i].width, v[i - 1].width + between(&v[i], &v[i - 1]) * MOST_SWELL);
	for (int i = count - 2; i >= 0; i--) v[i].width = fmin(v[i].width, v[i + 1].width + between(&v[i], &v[i + 1]) * MOST_SWELL);
	/* The slopes a straight taper from the last point kept may have and still pass all since. */
	double low = -INFINITY, high = INFINITY, turned = 0, widest = v[0].width;
	for (int i = 1; i < count; i++) {
		const double sx = v[i].x - v[i - 1].x, sy = v[i].y - v[i - 1].y, step = ons[i] - ons[i - 1];
		if (step < 1e-4) continue;
		double turn = 0;
		if (i + 1 < count) {
			const double bx = v[i + 1].x - v[i].x, by = v[i + 1].y - v[i].y, next = sqrt(bx * bx + by * by);
			/* Small as they are, a turn is as good as its sine. */
			turn = sx * bx + sy * by > 0 ? fabs(sx * by - sy * bx) / (step * (next > 0 ? next : 1)) : 1;
		}
		const double along = ons[i] - ons[from], slope = (v[i].width - v[from].width) / along;
		const double loose = fmax(TAPER_SLACK, v[i].width * 0.1), slack = loose / along;
		const bool is_off = slope < low - HAIR || slope > high + HAIR;
		if (i - 1 > from && (is_off || turned > MOST_TURN + HAIR || along > plate->size * LONGEST_EDGE + HAIR)) {
			kept[kept_count++] = from = i - 1;
			turned = 0;
			const double again = (v[i].width - v[from].width) / step;
			low = again - loose / step, high = again + loose / step;
		} else {
			low = fmax(low, slope - slack);
			high = fmin(high, slope + slack);
		}
		turned += turn;
		widest = fmax(widest, v[i].width);
	}
	if (kept[kept_count - 1] != count - 1) kept[kept_count++] = count - 1;
	if (kept_count < 2 || widest < 0.1) return;
	Ink *ink = press->ink;
	Laying l = {.plate = plate, .ink = ink, .v = v, .ons = ons, .count = count, .reach = spacing * WAY_OVER};
	l.way = runs_at(&l, 0);
	const int first = ink->knot_count;
	add_knot(plate, ink, (Knot){.at = {v[0].x, v[0].y}, .width = v[0].width});
	for (int k = 1; k < kept_count; k++) lay_to(&l, kept[k]);
	/* A plate laid a little off takes everything on it along. */
	for (int k = first; k < ink->knot_count; k++) ink->knots[k].at.x += press->dx, ink->knots[k].at.y += press->dy;
	ink->ends = with_room(plate->arena, ink->ends, ink->count, &ink->room, sizeof(int));
	ink->ends[ink->count++] = ink->knot_count;
}

/* --- What shows of a cut --- */

typedef struct {
	const Press *press;
	const Cut *cut;
	double zone, flick, under; /* how far under something the last place asked about is: just below 0, how near its edge */
	int n;                     /* of `held`, what's on the paper since it was last lifted */
} Burin;

/* How far a place is under something nearer, or past where its own surface or the page ends: over 0 it's hidden. */
static double look_at(Burin *b, double x, double y, double depth) {
	const Press *press = b->press;
	const Plate *plate = press->plate;
	*plate->work += press->has_forms ? 4 + plate->form_count * 7 : 4;
	b->under = FAR_OFF;
	if (press->sea) b->under = press->is_water ? sea_hides(press->sea, x, y, depth) : y - sea_top(press->sea, x);
	if (press->is_water) depth = 0;
	for (int i = 0; press->has_forms && i < plate->form_count; i++) {
		const Form *form = &plate->forms[i];
		if (form != press->but) b->under = fmax(b->under, cover_at(form, plate->work, x, y, depth, form == press->outlined ? 0.5 : 0.02));
	}
	/* Nothing's cut past the edge of the page, wherever the plate is laid. */
	const double px = x + press->dx, py = y + press->dy;
	const double off = fmax(fmax(-px, px - plate->w), fmax(-py, py - plate->h)) - HAIR;
	return fmax(b->under, off > 0 || !press->ends ? off : fmax(off, heap_outside(press->ends, x, y)));
}

/* Its width with all that's taken off it, at a share of the way over a piece of it. */
static double thin_at(const Burin *b, double width, const Place *from, const Place *to, double t) {
	const double whole = from->whole + (to->whole - from->whole) * t;
	if (width > 0 && whole < 1)
		width *= flick_at(b->cut->line, (from->along + (to->along - from->along) * t) * b->flick, whole, b->cut->flicks_round);
	return b->under > -b->zone ? width * (b->press->to + (1 - b->press->to) * smooth(-b->under / b->zone)) : width;
}

static void hold(Burin *b, double x, double y, double width) {
	Plate *plate = b->press->plate;
	if (b->n == plate->held_room) {
		plate->held = with_room(plate->arena, plate->held, b->n, &plate->held_room, sizeof(Place));
		plate->ons = arena_alloc(plate->arena, (size_t)plate->held_room * sizeof(double));
		plate->kept = arena_alloc(plate->arena, ((size_t)plate->held_room + 1) * sizeof(int));
	}
	plate->held[b->n++] = (Place){.x = x, .y = y, .width = width};
}

static void lift(Burin *b) {
	Place *v = b->press->plate->held;
	const double shortest = b->press->shortest;
	bool is_long = shortest == 0;
	for (int i = 1; i < b->n && !is_long; i++) is_long = between(&v[i], &v[0]) > shortest + HAIR;
	if (b->n > 1 && is_long) {
		*b->press->plate->work += b->n * 25.0;
		waver(b->press->plate, v, b->n);
		lay_thinned(b->press, v, b->n);
	}
	b->n = 0;
}

/* On from where it is, `wide` there, to a place; up from nothing and down to nothing halfway. */
static void put_down(Burin *b, Vec here, double wide, bool is_first, double x, double y, double width) {
	if (width > HAIR) {
		if (b->n == 0 && wide <= HAIR && !is_first) hold(b, (x + here.x) / 2, (y + here.y) / 2, 0);
		hold(b, x, y, width);
	} else if (b->n > 0) {
		hold(b, (x + here.x) / 2, (y + here.y) / 2, 0);
		lift(b);
	}
}

/* A line for each stretch of a cut that's on the paper: broken into flicks where it's light, thinned towards whatever stands
 * before it, and cut right where it goes under. */
void print_cut(const Press *press, const Cut *cut) {
	const Place *v = cut->v;
	if (cut->n < 1 || is_spent(press->plate)) return;
	const double spacing = press->hatch->spacing, fine = FINE * spacing;
	Burin b = {.press = press, .cut = cut, .zone = press->over * spacing, .flick = 1 / (FLICK_LENGTH * spacing), .under = FAR_OFF};
	double covered = v[0].width > HAIR ? look_at(&b, v[0].x, v[0].y, v[0].depth) : -1, nearness = b.under;
	/* Where it is now, and how wide it is there. */
	Vec here = {v[0].x, v[0].y};
	double wide = cut->n > 1 ? thin_at(&b, v[0].width, &v[0], &v[1], 0) : 0, before = 0;
	if (covered <= 0) put_down(&b, here, wide, true, here.x, here.y, wide);
	for (int i = 1; i < cut->n; i++) {
		const Place *from = &v[i - 1], *to = &v[i];
		const double deep = to->depth - from->depth, aw = from->width, bw = to->width;
		const double last = bw > HAIR ? look_at(&b, to->x, to->y, from->depth + deep) : -1, last_under = bw > HAIR ? b.under : FAR_OFF;
		const bool is_broken = to->whole < 1 || from->whole < 1;
		const bool is_near = fmax(nearness, last_under) > -b.zone - fine * 2 && covered <= 0 && last <= 0;
		const double dx = to->x - from->x, dy = to->y - from->y;
		const bool is_fine = (aw > HAIR || bw > HAIR) && (is_broken || is_near || (covered > 0) != (last > 0));
		const int steps = is_fine ? (int)fmax(ceil(sqrt(dx * dx + dy * dy) / fine - HAIR), 1) : 1;
		for (int step = 1; step <= steps; step++) {
			const bool is_last = step == steps;
			const double t = (double)step / steps, x = is_last ? to->x : from->x + dx * t, y = is_last ? to->y : from->y + dy * t;
			const double plain = is_last ? bw : aw > HAIR && bw > HAIR ? aw + (bw - aw) * t : 0;
			double next = last;
			if (is_last) b.under = last_under;
			else next = plain > HAIR ? look_at(&b, x, y, from->depth + deep * t) : -1;
			const double width = next > 0 ? 0 : thin_at(&b, plain, from, to, t);
			if ((covered > 0) != (next > 0) && plain > HAIR && aw > HAIR) {
				/* Halved until it's right at the edge. */
				const double kept = b.under;
				double low = 0, high = 1;
				for (int turn = 0; turn < 8; turn++) {
					const double middle = (low + high) / 2, at = before + (t - before) * middle;
					const double there = look_at(&b, from->x + dx * at, from->y + dy * at, from->depth + deep * at);
					if ((there > 0) == (covered > 0)) low = middle;
					else high = middle;
				}
				const double at = before + (t - before) * low, own = thin_at(&b, aw + (bw - aw) * at, from, to, at);
				if (own > HAIR && (covered > 0 || b.n > 0)) hold(&b, from->x + dx * at, from->y + dy * at, own);
				b.under = kept;
			}
			if (next > 0) lift(&b);
			else put_down(&b, here, wide, false, x, y, width);
			here = (Vec){x, y}, before = t, wide = width, covered = next;
		}
		before = 0;
		nearness = last_under;
	}
	lift(&b);
}
