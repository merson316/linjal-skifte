#include "cutout.h"

#include <math.h>
#include <string.h>

#include "color.h"

static int row_of(const Cutout *c, double y) { return (int)fmin(fmax(floor((y - c->top) / c->row), 0), CUT_ROWS - 1); }

void cutout_sort(Arena *arena, Cutout *c, double h) {
	double slid = 0;
	for (int i = 0; i < c->line_count; i++) slid += fabs(c->lines[i].slide.y);
	c->top = -slid, c->row = (h + slid * 2) / CUT_ROWS;
	int *starts = arena_alloc(arena, (CUT_ROWS + 2) * sizeof *starts), *sorted = NULL;
	/* How many there are in each row, and then which. */
	for (int filling = 0; filling < 2; filling++) {
		for (int i = 0; i < c->side_count; i++) {
			const double low = fmin(c->sides[i].a.y, c->sides[i].b.y), high = fmax(c->sides[i].a.y, c->sides[i].b.y);
			if (high < -slid || low > h + slid) continue;
			for (int row = row_of(c, low); row <= row_of(c, high); row++) {
				if (filling) sorted[starts[row + 1]++] = i;
				else starts[row + 2]++;
			}
		}
		if (filling) break;
		for (int row = 2; row <= CUT_ROWS + 1; row++) starts[row] += starts[row - 1];
		sorted = arena_alloc(arena, ((size_t)starts[CUT_ROWS + 1] + 1) * sizeof *sorted);
	}
	c->starts = starts, c->sorted = sorted;
}

Cutout *cutout_seen(Arena *arena, const Cropping *to, const Cutout *from, double h) {
	Cutout *c = arena_alloc(arena, sizeof *c);
	CutSide *sides = arena_alloc(arena, ((size_t)from->side_count + 1) * sizeof *sides);
	CutLine *lines = arena_alloc(arena, ((size_t)from->line_count + 1) * sizeof *lines);
	*c = *from;
	for (int i = 0; i < c->side_count; i++) {
		sides[i] = from->sides[i];
		sides[i].a = place_seen(to, sides[i].a), sides[i].b = place_seen(to, sides[i].b);
	}
	const Vec t = to->turned;
	for (int i = 0; i < c->line_count; i++) {
		const CutLine *one = &from->lines[i];
		lines[i] = (CutLine){place_seen(to, one->on), {one->along.x * t.x - one->along.y * t.y, one->along.x * t.y + one->along.y * t.x},
			{one->slide.x * t.x - one->slide.y * t.y, one->slide.x * t.y + one->slide.y * t.x}};
	}
	c->sides = sides, c->lines = lines;
	cutout_sort(arena, c, h);
	return c;
}

/* Which part of the picture a place is in. */
typedef struct {
	int part, swap; /* past the last of which cut, from 1, and past how many, if that swaps colours */
	Vec slid;
} Part;

static Part part_at(const Cutout *c, Vec at) {
	Part part = {0};
	for (int i = 0; i < c->line_count; i++) {
		if (!is_past(c->lines[i].on, c->lines[i].along, at)) continue;
		part.slid.x += c->lines[i].slide.x, part.slid.y += c->lines[i].slide.y;
		if (i < c->cut_count) part.part = i + 1, part.swap += c->swaps;
	}
	return part;
}

/* Over its own colour a piece takes another, so it's never lost. */
static int color_over(const Cutout *c, const Part *part, const int layer[2], int behind) {
	const int color = (c->bands[c->pieces[layer[0]].first + layer[1]] + part->swap) % c->color_count;
	if (layer[1] || color != behind) return color;
	for (int i = 0; i <= c->cut_count; i++)
		if (c->grounds[i] != color) return c->grounds[i];
	return (color + 1) % c->color_count;
}

/* The colour of a place, by which bands of each piece it's inside, a bit for each. */
static Rgba color_of(const Cutout *c, const Part *part, const uint16_t *inside) {
	int layers[2][2], found = 0;
	for (int i = c->piece_count - 1; i >= 0 && found < 2; i--) {
		const CutPiece *piece = &c->pieces[i];
		if (!(inside[i] & 1) || (c->cut_count && piece->part && piece->part - 1 != part->part)) continue;
		layers[found][0] = i;
		layers[found++][1] = __builtin_ctz(~(unsigned)inside[i]) - 1;
	}
	const int ground = c->swaps ? part->swap % c->color_count : c->grounds[part->part];
	if (!found) return c->colors[ground];
	const int *front = layers[0], *behind = layers[1], below = found > 1 ? color_over(c, part, behind, ground) : ground;
	const CutPiece *piece = &c->pieces[front[0]];
	/* Only a piece's innermost band lets another be seen. */
	if (found < 2 || !piece->mixes || front[1] < piece->count - 1) return c->colors[color_over(c, part, front, below)];
	const int over = color_over(c, part, front, ground);
	if (c->blends) return color_shade(color_mix(c->colors[over], c->colors[below], 0.5), -0.12);
	const float *throws = &c->throws[(front[0] * MOST_BANDS + c->pieces[behind[0]].first + behind[1]) * c->color_count];
	int best = 0;
	double least = INFINITY;
	for (int i = 0; i < c->color_count; i++) {
		double cost = throws[i] + (i == over ? 100 : 0) + (i == below ? 50 : 0);
		if (memchr(c->grounds, i, (size_t)c->cut_count + 1)) cost += 0.7;
		if (cost < least) best = i, least = cost;
	}
	return c->colors[best];
}

typedef struct {
	double x;
	uint8_t piece, band;
} Crossing;

static void in_order(Crossing *all, int count) {
	for (int i = 1; i < count; i++) {
		const Crossing one = all[i];
		int at = i;
		for (; at > 0 && all[at - 1].x > one.x; at--) all[at] = all[at - 1];
		all[at] = one;
	}
}

/* Where a side is at a height; false if it doesn't come there. */
static inline bool crosses(const CutSide *side, double y, double *x) {
	if ((side->a.y > y) == (side->b.y > y)) return false;
	*x = (side->b.x - side->a.x) * (y - side->a.y) / (side->b.y - side->a.y) + side->a.x;
	return true;
}

void cutout_walk(const Cutout *c, double y, double w, void (*from)(void *held, double x, Rgba color), void *held) {
	enum { MOST_CROSSINGS = 4096 };
	Crossing stops[MOST_LINES + 1], found[MOST_CROSSINGS];
	int stop_count = 0;
	for (int i = 0; i < c->line_count; i++) {
		const CutLine *line = &c->lines[i];
		const double x = line->along.y != 0 ? line->on.x + (y - line->on.y) * line->along.x / line->along.y : 0;
		if (x > 0 && x < w) stops[stop_count++].x = x;
	}
	in_order(stops, stop_count);
	stops[stop_count].x = w;
	double left = 0;
	for (int i = 0; i <= stop_count; left = stops[i++].x) {
		if (stops[i].x <= left) continue;
		const Part part = part_at(c, (Vec){(left + stops[i].x) / 2, y});
		const double there = y - part.slid.y;
		uint16_t inside[MOST_MID_PIECES] = {0};
		int count = 0;
		const int row = row_of(c, there);
		for (int k = c->starts[row]; k < c->starts[row + 1]; k++) {
			const CutSide *side = &c->sides[c->sorted[k]];
			double x;
			if (!crosses(side, there, &x)) continue;
			x += part.slid.x;
			if (x <= left) inside[side->piece] ^= 1 << side->band;
			else if (x < stops[i].x && count < MOST_CROSSINGS) found[count++] = (Crossing){x, side->piece, side->band};
		}
		in_order(found, count);
		from(held, left, color_of(c, &part, inside));
		for (int k = 0; k < count; k++) {
			inside[found[k].piece] ^= 1 << found[k].band;
			if (k + 1 == count || found[k + 1].x > found[k].x) from(held, found[k].x, color_of(c, &part, inside));
		}
	}
}

static Rgba color_at(const Cutout *c, Vec at) {
	const Part part = part_at(c, at);
	const Vec there = {at.x - part.slid.x, at.y - part.slid.y};
	uint16_t inside[MOST_MID_PIECES] = {0};
	const int row = row_of(c, there.y);
	for (int k = c->starts[row]; k < c->starts[row + 1]; k++) {
		const CutSide *side = &c->sides[c->sorted[k]];
		double x;
		if (crosses(side, there.y, &x) && x > there.x) inside[side->piece] ^= 1 << side->band;
	}
	return color_of(c, &part, inside);
}

/* --- The lines between the colours --- */

typedef struct {
	Arena *arena;
	const Cutout *cut;
	double w, h;
	Polys edges;
	double *stops; /* where something crosses the one that's looked at, from 0 to 1 */
	int count, room;
} Edges;

/* At so many parts of a whole. */
static void stop_at(Edges *e, double parts, double whole) {
	const double at = whole == 0 ? 0 : parts / whole;
	if (!(at > 0 && at < 1)) return;
	if (e->count == e->room) {
		double *grown = arena_alloc(e->arena, (size_t)(e->room += 256) * sizeof(double));
		if (e->count) memcpy(grown, e->stops, (size_t)e->count * sizeof(double));
		e->stops = grown;
	}
	int k = e->count++;
	for (; k > 0 && e->stops[k - 1] > at; k--) e->stops[k] = e->stops[k - 1];
	e->stops[k] = at;
}

/* Where the sides cross it, slid so far. */
static void stop_at_sides(Edges *e, Vec a, Vec b, Vec slid) {
	const Cutout *c = e->cut;
	a = (Vec){a.x - slid.x, a.y - slid.y}, b = (Vec){b.x - slid.x, b.y - slid.y};
	const Vec way = {b.x - a.x, b.y - a.y};
	const double left = fmin(a.x, b.x), right = fmax(a.x, b.x);
	const int first = row_of(c, fmin(a.y, b.y)), last = row_of(c, fmax(a.y, b.y));
	for (int k = c->starts[first]; k < c->starts[last + 1]; k++) {
		const CutSide *side = &c->sides[c->sorted[k]];
		if (fmax(side->a.x, side->b.x) < left || fmin(side->a.x, side->b.x) > right) continue;
		const Vec to = {side->b.x - side->a.x, side->b.y - side->a.y}, off = {side->a.x - a.x, side->a.y - a.y};
		const double cross = way.x * to.y - way.y * to.x;
		if (cross == 0) continue;
		const double there = (off.x * way.y - off.y * way.x) / cross;
		if (there > -1e-9 && there < 1 + 1e-9) stop_at(e, off.x * to.y - off.y * to.x, cross);
	}
}

/* Whether a side before this one lies there too: the bands of what's flat below have that in common. */
static bool lies_on_another(const Cutout *c, int number, Vec at) {
	const int row = row_of(c, at.y);
	for (int k = c->starts[row]; k < c->starts[row + 1]; k++) {
		const CutSide *side = &c->sides[c->sorted[k]];
		if (c->sorted[k] < number && hypot(at.x - side->a.x, at.y - side->a.y) + hypot(at.x - side->b.x, at.y - side->b.y) < hypot(side->b.x - side->a.x, side->b.y - side->a.y) + 1e-9)
			return true;
	}
	return false;
}

/* Keeps what of it has another colour on its other side; of a side that has slid, only where all has slid as far. */
static void keep_edge(Edges *e, Vec a, Vec b, const Vec *slid, int number) {
	const Vec way = {b.x - a.x, b.y - a.y};
	const double length = hypot(way.x, way.y);
	if (length == 0) return;
	const Cutout *c = e->cut;
	for (int i = 0; i < c->line_count; i++) {
		const CutLine *line = &c->lines[i];
		stop_at(e, (line->on.x - a.x) * line->along.y - (line->on.y - a.y) * line->along.x, way.x * line->along.y - way.y * line->along.x);
	}
	stop_at(e, -a.x, way.x), stop_at(e, e->w - a.x, way.x), stop_at(e, -a.y, way.y), stop_at(e, e->h - a.y, way.y);
	const double off = 0.02 / length;
	Vec kept[2] = {a, a};
	bool is_on = false;
	for (int i = 0; i <= e->count; i++) {
		const double from = i ? e->stops[i - 1] : 0, to = i < e->count ? e->stops[i] : 1;
		if ((to - from) * length < 1e-3) continue;
		const Vec at = {a.x + way.x * (from + to) / 2, a.y + way.y * (from + to) / 2};
		bool shows = at.x > 0 && at.x < e->w && at.y > 0 && at.y < e->h;
		if (shows && slid) {
			const Part part = part_at(c, at);
			shows = hypot(part.slid.x - slid->x, part.slid.y - slid->y) < 1e-3 && !lies_on_another(c, number, (Vec){at.x - slid->x, at.y - slid->y});
		}
		if (shows) {
			const Rgba one = color_at(c, (Vec){at.x - way.y * off, at.y + way.x * off}), other = color_at(c, (Vec){at.x + way.y * off, at.y - way.x * off});
			shows = memcmp(&one, &other, sizeof one) != 0;
		}
		/* From one place where something crosses it to the next, so that a line starts and ends where others do. */
		if (!shows) {
			is_on = false;
			continue;
		}
		if (!is_on) kept[1] = (Vec){a.x + way.x * from, a.y + way.y * from};
		kept[0] = kept[1];
		kept[1] = (Vec){a.x + way.x * to, a.y + way.y * to};
		polys_add(e->arena, &e->edges, kept, 2);
		is_on = true;
	}
	e->count = 0;
}

/* Whether all from one place to the other is in one part of the picture, and that has slid another way. */
static bool is_elsewhere(const Cutout *c, Vec a, Vec b, Vec slid) {
	for (int i = 0; i < c->line_count; i++)
		if (is_past(c->lines[i].on, c->lines[i].along, a) != is_past(c->lines[i].on, c->lines[i].along, b)) return false;
	const Part part = part_at(c, a);
	return hypot(part.slid.x - slid.x, part.slid.y - slid.y) >= 1e-3;
}

Polys cutout_edges(Arena *arena, const Cutout *c, double w, double h) {
	enum { STEPS = 48, MOST_SLID = 64 };
	Edges e = {.arena = arena, .cut = c, .w = w, .h = h};
	/* How far the parts that the lines make of the picture have slid. */
	Vec slid[MOST_SLID];
	int slid_count = 0;
	for (int i = 0; i < STEPS * STEPS; i++) {
		const Part part = part_at(c, (Vec){(i % STEPS + 0.5) / STEPS * w, (i / STEPS + 0.5) / STEPS * h});
		int k = 0;
		while (k < slid_count && hypot(slid[k].x - part.slid.x, slid[k].y - part.slid.y) > 1e-3) k++;
		if (k == slid_count && k < MOST_SLID) slid[slid_count++] = part.slid;
	}
	const Vec corners[] = {{0, 0}, {w, 0}, {w, h}, {0, h}, {0, 0}};
	for (int i = 0; i < 4; i++) polys_add(arena, &e.edges, &corners[i], 2);
	const double far = (w + h) * 2;
	for (int i = 0; i < c->line_count; i++) {
		const CutLine *line = &c->lines[i];
		const double scale = far / hypot(line->along.x, line->along.y);
		const Vec a = {line->on.x - line->along.x * scale, line->on.y - line->along.y * scale}, b = {line->on.x + line->along.x * scale, line->on.y + line->along.y * scale};
		for (int k = 0; k < slid_count; k++) stop_at_sides(&e, a, b, slid[k]);
		keep_edge(&e, a, b, NULL, 0);
	}
	for (int k = 0; k < slid_count; k++)
		for (int i = 0; i < c->side_count; i++) {
			const Vec a = {c->sides[i].a.x + slid[k].x, c->sides[i].a.y + slid[k].y}, b = {c->sides[i].b.x + slid[k].x, c->sides[i].b.y + slid[k].y};
			if (fmax(a.x, b.x) < 0 || fmin(a.x, b.x) > w || fmax(a.y, b.y) < 0 || fmin(a.y, b.y) > h || is_elsewhere(c, a, b, slid[k])) continue;
			stop_at_sides(&e, a, b, slid[k]);
			keep_edge(&e, a, b, &slid[k], i);
		}
	return e.edges;
}
