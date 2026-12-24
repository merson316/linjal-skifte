#include <string.h>

#include "engraving_parts.h"

/* A cloud, which is a heap of balls run together, and what any thing hides: the rest of Linjal's patternEngravingForms.ts. */

/* --- What's over a place --- */

#define PARTS 36 /* into how many squares each way a form's box is parted */

static int part_in(double at, double size) { return (int)clamp(floor(at / size), 0, PARTS - 1); }

int near_part(const Near *near, double x, double y) {
	return part_in(y - near->min_y, near->tall) * PARTS + part_in(x - near->min_x, near->wide);
}

/* The balls that reach each part, or come within `spare` of their size or `about` px of it. */
Near near_make(Arena *arena, const Ball *balls, int count, Reach reach, double spare, double about) {
	Near near = {reach.min_x, reach.min_y, (reach.max_x - reach.min_x) / PARTS, (reach.max_y - reach.min_y) / PARTS,
		arena_alloc(arena, (PARTS * PARTS + 2) * sizeof(int)), NULL};
	/* Counted first, then put in their places: a part's end is where the next one starts. */
	for (int turn = 0; turn < 2; turn++) {
		int *at = near.starts + 2 - turn;
		for (int i = 0; i < count; i++) {
			const Ball *b = &balls[i];
			const double r = b->r * (1 + spare) + about;
			const int left = part_in(b->x - r - near.min_x, near.wide), right = part_in(b->x + r - near.min_x, near.wide);
			for (int row = part_in(b->y - r - near.min_y, near.tall); row <= part_in(b->y + r - near.min_y, near.tall); row++)
				for (int column = left; column <= right; column++) {
					int *own = &at[row * PARTS + column];
					if (turn) near.balls[*own] = i;
					++*own;
				}
		}
		if (turn) break;
		for (int i = 2; i <= PARTS * PARTS + 1; i++) near.starts[i] += near.starts[i - 1];
		near.balls = arena_alloc(arena, (size_t)near.starts[PARTS * PARTS + 1] * sizeof(int));
	}
	return near;
}

/* Whether a ball is cut into by the open end, whose own edge isn't the form's. */
static bool is_by_mouth(const Form *form, const Ball *b) {
	const double x = b->x - form->mouth.x, y = b->y - form->mouth.y, z = b->z - form->mouth.z, reach = form->mouth_radius * 1.3;
	return form->has_mouth && x * x + y * y + z * z < reach * reach;
}

void cover_make(Plate *plate, Form *form, double about) {
	const Reach *r = &form->reach;
	form->near_reach = (Reach){r->min_x - about, r->min_y - about, r->max_x + about, r->max_y + about};
	form->near = near_make(plate->arena, form->balls, form->ball_count, form->near_reach, 0, about);
}

/* What a form has in front of a place, or how far its edge is. `slack` is how much nearer a ball has to be to count as in
 * front, in its own thickness. */
double cover_at(const Form *form, double *work, double x, double y, double depth, double slack) {
	const Reach *reach = &form->near_reach;
	const Spot mouth = form->mouth, facing = form->facing;
	double most = FAR_OFF;
	if (x < reach->min_x || x > reach->max_x || y < reach->min_y || y > reach->max_y) return most;
	const int part = near_part(&form->near, x, y);
	/* So far under something nobody asks how far. */
	for (int k = form->near.starts[part]; k < form->near.starts[part + 1] && most < 6; k++) {
		++*work;
		const Ball *b = &form->balls[form->near.balls[k]];
		const double r = b->r;
		if (b->z + r <= depth - HAIR) continue;
		const double dx = x - b->x, dy = y - b->y, square = dx * dx + dy * dy, left = r * r - square;
		/* An outline lies right on the edge of what it's the outline of, which isn't before it. */
		if (left <= HAIR) {
			/* Beside it, and behind where it turns out of sight. */
			if (b->z > depth + r * (slack + 0.1) && !is_by_mouth(form, b)) most = fmax(most, r - sqrt(square));
			continue;
		}
		double front = b->z + sqrt(left);
		if (form->has_mouth && (x - mouth.x) * facing.x + (y - mouth.y) * facing.y + (front - mouth.z) * facing.z > 0 && is_by_mouth(form, b)) {
			if (facing.z < 0.02) continue;
			/* Cut off flat: what's seen there is the cut, whose own edge isn't under it. */
			front = mouth.z - ((x - mouth.x) * facing.x + (y - mouth.y) * facing.y) / facing.z;
			const double ax = x - mouth.x, ay = y - mouth.y, az = front - mouth.z;
			if (sqrt(ax * ax + ay * ay + az * az) > form->mouth_radius - HAIR) continue;
		}
		most = fmax(most, fmin(front - depth - fmax(r * slack, 0.05), r - sqrt(square)));
	}
	return most;
}

/* --- Heaps --- */

struct Heap {
	int count; /* of its balls that aren't its foot's */
	Near near;
	/* What one that lies flat rests on: a level line, some of its lines drawn level towards it. */
	bool has_foot;
	double from, to, y, z, reach, level;
	double line_y; /* lines stop just short of it, as it's drawn as one line */
	/* Its lines' heights and how dark it is over the page, once they've been asked for. */
	Field field;
	double *courses, *darks;
};

#define UNDER 0.2      /* how much of a billow's fall towards its foot its lines follow */
#define LEAST_FALL 0.6 /* the least a cloud's lines go on down the page for each px down it: under 1 they lie apart */

/* How far a place is outside all of its balls. */
static double outside_balls(const Form *form, double x, double y) {
	const Heap *heap = form->heap;
	const int part = near_part(&heap->near, x, y);
	double most = FAR_OFF;
	for (int k = heap->near.starts[part]; k < heap->near.starts[part + 1]; k++) {
		const Ball *b = &form->balls[heap->near.balls[k]];
		const double dx = x - b->x, dy = y - b->y;
		most = fmax(most, b->r - sqrt(dx * dx + dy * dy));
	}
	return -most;
}

double heap_outside(const Form *form, double x, double y) {
	const double outside = outside_balls(form, x, y);
	return form->heap->has_foot ? fmax(outside, y - form->heap->line_y) : outside;
}

double heap_front(const Form *form, double x, double y) {
	const Near *near = &form->heap->near;
	const int part = near_part(near, x, y);
	double most = FAR_OFF;
	for (int k = near->starts[part]; k < near->starts[part + 1]; k++) {
		const Ball *b = &form->balls[near->balls[k]];
		const double dx = x - b->x, dy = y - b->y, left = b->r * b->r - dx * dx - dy * dy;
		if (left > 0) most = fmax(most, b->z + sqrt(left));
	}
	return most;
}

/* A cloud: a row of five large billows, each with some in front of it for its face and some round its top. */
void cloud_make(Plate *plate, Form *form, Vec at, double radius) {
	enum { HEADS = 5, FACES = 4, BILLOWS = 7, ALL = HEADS * (1 + FACES + BILLOWS) };
	const EngravedForm *own = form->own;
	const double flat = own->flatness, low = 1 - 0.62 * flat, foot = at.y + radius * 0.3 * low;
	/* In front of those that hang higher. */
	const double z = plate->is_outdoors ? own->y * plate->unit * 2 : radius * 0.4;
	Rng rng = rng_make(plate->seed * 131 + own_place(own->id) * 977.0 + 5);
	Ball heap[ALL];
	int count = HEADS;
/* Laid flat, its billows are lower and lie farther to the sides, all on one foot. */
#define SETTLED(at, own) lerp(at, fmin(at, foot - (own)), flat)
	for (int i = 0; i < HEADS; i++) {
		const double t = (i + 0.5) / HEADS - 0.5, r = radius * (0.6 - fabs(t) * 0.72) * (0.82 + rng_next(&rng) * 0.36) * low;
		const double wide = 1 + 0.9 * flat * (1 - fabs(t) * 1.8), x = at.x + t * radius * 2.1, y = at.y + radius * 0.22 * low - r * 0.5;
		heap[i] = (Ball){x, SETTLED(y, r), z + r * 0.5, r};
		for (int k = 0; k < FACES; k++) {
			const double a = rng_next(&rng) * TAU, out = r * (0.2 + rng_next(&rng) * 0.45), near = r * (0.95 + rng_next(&rng) * 0.25);
			const double size = r * (0.26 + rng_next(&rng) * 0.24);
			heap[count++] = (Ball){x + cos(a) * out * 1.2 * wide, SETTLED(y + sin(a) * out * 0.8, size), z + near, size};
		}
		for (int k = 0; k < BILLOWS; k++) {
			const double a = -M_PI * (-0.16 + 1.32 * (k + rng_next(&rng) * 0.8) / BILLOWS), under = sin(a) > 0 ? 0.75 : 1;
			const double size = r * (0.3 + rng_next(&rng) * 0.3) * under, out = r * (0.78 + rng_next(&rng) * 0.2);
			heap[count++] = (Ball){x + cos(a) * out * wide, SETTLED(y + sin(a) * out * under, size), z + r * (0.35 + rng_next(&rng) * 0.6), size};
		}
	}
	Heap *h = form->heap = arena_alloc(plate->arena, sizeof(Heap));
	h->count = count;
	int laid = 0;
	if (flat > 0) {
		/* As far to the sides as it's near its foot. */
		double from = INFINITY, to = -INFINITY;
		for (int i = 0; i < count; i++)
			if (i < HEADS || foot - heap[i].y < heap[i].r * 1.6) from = fmin(from, heap[i].x), to = fmax(to, heap[i].x);
		h->has_foot = true;
		h->from = from, h->to = to, h->y = foot, h->z = z + radius * 0.2, h->reach = radius * 0.07, h->level = flat * 0.8;
		h->line_y = foot - plate->size * 0.4;
		laid = (int)fmax(ceil((to - from) / (h->reach * 0.4) - HAIR), 1) + 1;
	}
	form->balls = arena_alloc(plate->arena, (size_t)(count + laid) * sizeof(Ball));
	memcpy(form->balls, heap, sizeof heap);
	/* The foot as balls so close together that they end in a line, drawn in at its two ends. */
	for (int i = 0; i < laid; i++) {
		const double size = h->reach * (0.35 + 0.65 * smooth(fmin(i, laid - 1 - i) / 4));
		form->balls[count++] = (Ball){h->from + (h->to - h->from) * i / (laid - 1), foot - size, h->z, size};
	}
	form->ball_count = count;
	form->shades = form->balls;
	form->shade_count = HEADS;
	h->near = near_make(plate->arena, form->balls, count, reach_of(form->balls, count), 0.28, 0);
}

/* Each corner of a grid with those round it, so nothing on it turns sharply. */
static void even_out(Arena *arena, double *values, const Field *field) {
	const int count = field_count(field), columns = field->columns;
	double *before = arena_alloc(arena, (size_t)count * sizeof(double));
	for (int turn = 0; turn < 3; turn++) {
		const int by = turn == 1 ? columns : 1;
		memcpy(before, values, (size_t)count * sizeof(double));
		for (int k = by; k < count - by; k++)
			if (by > 1 || (k % columns > 0 && k % columns < columns - 1))
				values[k] = as_float(before[k] * 0.5 + (before[k - by] + before[k + by]) * 0.25);
	}
}

/* Its heights, how its lines run over them and how dark it is, over the page. */
static void measure(const Plate *plate, const Form *form, const Lit *lit) {
	Heap *heap = form->heap;
	const Reach *reach = &form->reach;
	const double step = clamp(plate->size * 0.75, 2, 40), bend = plate->e->bend;
	heap->field = (Field){reach->min_x, reach->min_y, step, (int)ceil((reach->max_x - reach->min_x) / step) + 1,
		(int)ceil((reach->max_y - reach->min_y) / step) + 1};
	const int columns = heap->field.columns, count = field_count(&heap->field);
	*plate->work += count * 30.0;
	Arena *arena = arena_new();
	double *heights = arena_alloc(arena, (size_t)count * sizeof(double)), *creases = arena_alloc(arena, (size_t)count * sizeof(double));
	double *courses = heap->courses = arena_alloc(plate->arena, (size_t)count * sizeof(double)), largest = 0, ground = INFINITY;
	heap->darks = arena_alloc(plate->arena, (size_t)count * sizeof(double));
	for (int i = 0; i < heap->count; i++) {
		largest = fmax(largest, form->balls[i].r);
		ground = fmin(ground, form->balls[i].z);
	}
	const double soft = largest * 0.035; /* how far one billow runs into the next */
	for (int k = 0; k < count; k++) {
		const Vec at = corner_at(&heap->field, k);
		double sum = 0, laid = 0, highest = 0;
		const int part = near_part(&heap->near, at.x, at.y);
		for (int i = heap->near.starts[part]; i < heap->near.starts[part + 1]; i++) {
			if (heap->near.balls[i] >= heap->count) continue;
			const Ball *b = &form->balls[heap->near.balls[i]];
			const double r = b->r, dx = (at.x - b->x) / r, dy = (at.y - b->y) / r, far = dx * dx + dy * dy;
			if (far >= 1.6) continue;
			const double own = b->z - ground, up = own + r * (1 - far * 0.9);
			highest = fmax(highest, up);
			sum += exp(up / soft);
			/* Its lines run over the top of it and lie level below, or they'd close in rings there. */
			const double low = dy > 0 ? far - dy * dy * (1 - UNDER) * (1 - smooth((far - 0.98) / 0.5)) : far;
			laid += exp((own + r * (1 - low * 0.9)) / soft);
		}
		heights[k] = as_float(soft * log(sum + 1));
		const double down = heap->has_foot ? clamp((at.y - reach->min_y) / (heap->y - reach->min_y), 0, 1) : 0;
		courses[k] = as_float(soft * log(laid + 1) * (1 - heap->level * down));
		/* Down where two of them meet, less light comes in. */
		creases[k] = as_float(clamp((heights[k] - highest) / soft, 0, 1));
	}
	/* Behind a billow's foot the lines go on down the next one, never back up in rings. */
	for (int k = columns; k < count; k++)
		courses[k] = as_float(fmax(courses[k] * bend, courses[k - columns] * (k < columns * 2 ? bend : 1) + (LEAST_FALL - 1) * step));
	for (int k = 0; k < columns; k++) courses[k] = as_float(courses[k] * bend);
	even_out(arena, courses, &heap->field);
	double *across, *down;
	slopes_of(arena, &heap->field, heights, &across, &down);
	for (int k = 0; k < count; k++) {
		const Vec at = corner_at(&heap->field, k);
		if (outside_balls(form, at.x, at.y) >= step * 2) continue;
		const double nz = 1 / sqrt(across[k] * across[k] + down[k] * down[k] + 1);
		heap->darks[k] = as_float(dark_at(lit, (Spot){at.x, at.y, heights[k]}, (Spot){-across[k] * nz, -down[k] * nz, nz}, creases[k]));
	}
	arena_free(arena);
}

void heap_cut(const Press *press, Form *form, const Lit *lit, double angle) {
	Heap *heap = form->heap;
	if (!heap->courses) measure(press->plate, form, lit);
	Arena *arena = arena_new();
	const int count = field_count(&heap->field);
	const double c = cos(angle), s = sin(angle);
	double *us = arena_alloc(arena, (size_t)count * sizeof(double)), *alongs = arena_alloc(arena, (size_t)count * sizeof(double));
	for (int k = 0; k < count; k++) {
		const Vec at = corner_at(&heap->field, k);
		us[k] = as_float((at.y * c - at.x * s + heap->courses[k]) / press->hatch->spacing + HAIR);
		alongs[k] = as_float(at.x * c + at.y * s);
	}
	cut_field(press, &heap->field, us, heap->darks, alongs, form);
	arena_free(arena);
}

/* Which stretches of a ball's edge on the page lie outside all the others, as turns from and to: how many. */
static int open_arcs(const Form *form, int own, Vec *shut, Vec *open) {
	const Ball *b = &form->balls[own];
	const double r = b->r;
	int shuts = 0, count = 0;
	for (int i = 0; i < form->ball_count; i++) {
		const double dx = form->balls[i].x - b->x, dy = form->balls[i].y - b->y, other = form->balls[i].r, far = hypot(dx, dy);
		if (i == own || far >= r + other || far + other <= r) continue;
		if (far + r <= other) return 0;
		const double half = acos(clamp((far * far + r * r - other * other) / (2 * far * r), -1, 1));
		const double from = mod(atan2(dy, dx) - half, TAU), to = from + half * 2;
		for (int turn = 0; turn <= (to > TAU); turn++) {
			const Vec arc = turn ? (Vec){0, to - TAU} : (Vec){from, fmin(to, TAU)};
			int at = shuts++;
			for (; at > 0 && shut[at - 1].x > arc.x; at--) shut[at] = shut[at - 1];
			shut[at] = arc;
		}
	}
	if (!shuts) {
		open[0] = (Vec){0, TAU};
		return TAU * r > 1;
	}
	double at = 0;
	for (int i = 0; i < shuts; i++) {
		if (shut[i].x > at) open[count++] = (Vec){at, shut[i].x};
		at = fmax(at, shut[i].y);
	}
	if (at < TAU) {
		/* The last goes on into the first. */
		if (count && open[0].x == 0) open[0].x = at - TAU;
		else open[count++] = (Vec){at, TAU};
	}
	int kept = 0;
	for (int i = 0; i < count; i++)
		if ((open[i].y - open[i].x) * r > 1) open[kept++] = open[i];
	return kept;
}

void heap_outline(const Press *press, const Form *form) {
	const Heap *heap = form->heap;
	Plate *plate = press->plate;
	if (heap->has_foot) {
		const Cut *cut = new_cut(plate, 0);
		const int steps = (int)fmax(ceil((heap->to - heap->from) / LINE_STEP - HAIR), 8);
		for (int k = 0; k <= steps; k++) {
			const double t = (double)k / steps;
			outline_add(press, (Spot){lerp(heap->from, heap->to, t), heap->y, heap->z}, (Spot){0, 1, 0}, 0.6 * smooth(fmin(t, 1 - t) * 6));
		}
		print_cut(press, cut);
	}
	Vec *shut = arena_alloc(plate->arena, (size_t)form->ball_count * 2 * sizeof(Vec));
	Vec *open = arena_alloc(plate->arena, ((size_t)form->ball_count * 2 + 1) * sizeof(Vec));
	for (int i = 0; i < heap->count; i++) {
		const Ball *b = &form->balls[i];
		const int arcs = open_arcs(form, i, shut, open);
		for (int arc = 0; arc < arcs; arc++) {
			const double from = open[arc].x, turned = open[arc].y - from;
			const int count = (int)fmax(ceil(turned * b->r / LINE_STEP), 6);
			const Cut *cut = new_cut(plate, 0);
			for (int k = 0; k <= count; k++) {
				const double turn = from + turned * k / count, x = cos(turn), y = sin(turn);
				/* Each billow's a stroke of its own, drawn in where it meets the next. */
				const double near = fmin(k, count - k) * turned * b->r / count / (plate->size * 2.5);
				const double swell = turned >= TAU ? 1 : 0.3 + 0.7 * fmin(near, 1);
				outline_add(press, (Spot){b->x + x * b->r, b->y + y * b->r, b->z}, (Spot){x, y, 0},
					swell * (heap->has_foot ? smooth((heap->y - b->y - b->r * y) / heap->reach) : 1));
			}
			print_cut(press, cut);
		}
	}
}
