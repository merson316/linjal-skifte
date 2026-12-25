#include <string.h>

#include "scene_parts.h"
#include "topology.h"

/* Linjal's lines that flow side by side through a field of turns, kept about as far apart as `size`
 * all along: straight along the angle when even, swirling as they get irregular. */

typedef struct Spot {
	Vec at;
	int next; /* in the same square, counted from 1 */
} Spot;

typedef struct {
	Maker *m;
	const Noise *noise;
	double apart, step, base, swirl;
	int columns, rows;
	int *first; /* where every line's points are, in squares of `apart`, so nearness is asked of a few */
	Spot *spots;
	int spot_count, spot_room;
} Field;

static double turn_at(const Field *f, Vec at) {
	return f->base + (noise_at(f->noise, at.x, at.y) - 0.5) * f->swirl;
}

static int square_of(const Field *f, Vec at) {
	int c = (int)floor(at.x / f->apart), r = (int)floor(at.y / f->apart);
	return (r + 1) * f->columns + c + 1;
}

static bool is_clear(const Field *f, Vec at, double closest) {
	int middle = square_of(f, at);
	for (int dr = -1; dr <= 1; dr++)
		for (int dc = -1; dc <= 1; dc++)
			for (int s = f->first[middle + dr * f->columns + dc]; s; s = f->spots[s - 1].next)
				if (hypot(f->spots[s - 1].at.x - at.x, f->spots[s - 1].at.y - at.y) < closest) return false;
	return true;
}

static bool is_in_box(const Field *f, Vec at) {
	return at.x >= 0 && at.x <= f->m->w && at.y >= 0 && at.y <= f->m->h;
}

/* Half a step to see which way, then the whole step that way. */
static Vec step_from(const Field *f, Vec at, int way) {
	double turn = turn_at(f, at);
	Vec half = {at.x + cos(turn) * f->step * 0.5 * way, at.y + sin(turn) * f->step * 0.5 * way};
	turn = turn_at(f, half);
	return (Vec){at.x + cos(turn) * f->step * way, at.y + sin(turn) * f->step * way};
}

/* As many steps again through land that has drifted, up to the box's edge. */
static int retrace(const Field *f, Vec at, int way, Vec *spots, int count) {
	int n = 0;
	while (n < count) {
		Vec next = step_from(f, at, way);
		if (!is_in_box(f, next)) break;
		spots[n++] = at = next;
	}
	return n;
}

/* On from a place one way or the other until something's in the way: how many points. */
static int trace(const Field *f, Vec at, int way, Vec *spots, int most) {
	int n = 0;
	while (n < most) {
		Vec next = step_from(f, at, way);
		if (!is_in_box(f, next) || !is_clear(f, next, f->apart * 0.5)) break;
		/* A line that curls back onto itself stops before it crosses. */
		bool own = false;
		for (int i = 0; i < n - 4 && !own; i++)
			own = hypot(spots[i].x - next.x, spots[i].y - next.y) < f->apart * 0.5;
		if (own) break;
		spots[n++] = at = next;
	}
	return n;
}

static void take(Field *f, const Vec *line, int count) {
	if (f->spot_count + count > f->spot_room) {
		int room = (f->spot_count + count) * 2;
		Spot *grown = arena_alloc(f->m->arena, (size_t)room * sizeof(Spot));
		if (f->spot_count) memcpy(grown, f->spots, (size_t)f->spot_count * sizeof(Spot));
		f->spots = grown;
		f->spot_room = room;
	}
	for (int i = 0; i < count; i++) {
		int *first = &f->first[square_of(f, line[i])];
		f->spots[f->spot_count++] = (Spot){line[i], *first};
		*first = f->spot_count;
	}
}

/* Where lines may start: a shuffled grid. */
static Vec *starts_of(const Field *f, Rng *rng, int *count) {
	double apart = f->apart;
	Vec *starts = arena_alloc(f->m->arena, (size_t)f->columns * f->rows * sizeof(Vec));
	int n = 0;
	for (double y = apart / 2; y < f->m->h; y += apart)
		for (double x = apart / 2; x < f->m->w; x += apart) {
			starts[n].x = x + (rng_next(rng) - 0.5) * apart * 0.8;
			starts[n++].y = y + (rng_next(rng) - 0.5) * apart * 0.8;
		}
	for (int i = n - 1; i > 0; i--) {
		int j = (int)(rng_next(rng) * (i + 1));
		Vec kept = starts[i];
		starts[i] = starts[j];
		starts[j] = kept;
	}
	*count = n;
	return starts;
}

void add_flow(Maker *m) {
	const Pattern *p = m->p;
	const int marks = mark_count(p);
	Rng rng = rng_make(p->seed);
	Field f = {.m = m, .apart = fmax(fmax(p->size, sqrt(m->w * m->h / 1800)), 4),
		.base = p->angle * TAU / 360, .swirl = TAU * (0.15 + p->stray * 1.6)};
	Noise rest = noise_make(m->arena, p->seed + 11.0, f.apart * 7, 0.3), moved = rest;
	double drift = p->finish.field_shift - js_round(p->finish.field_shift);
	noise_drift(&moved, drift, p->finish.field_reach);
	f.noise = &rest;
	f.step = f.apart * 0.3;
	f.columns = (int)(m->w / f.apart) + 3;
	f.rows = (int)(m->h / f.apart) + 3;
	f.first = arena_alloc(m->arena, (size_t)f.columns * f.rows * sizeof(int));
	int most = (int)ceil(fmax(m->w, m->h) * 2 / f.step), start_count;
	const Vec *starts = starts_of(&f, &rng, &start_count);
	Vec *back = arena_alloc(m->arena, (size_t)most * sizeof(Vec));
	Vec *line = arena_alloc(m->arena, ((size_t)most * 2 + 1) * sizeof(Vec));
	Polys lines = {0};
	int(*laid)[3] = arena_alloc(m->arena, ((size_t)start_count + 1) * sizeof *laid); /* start, steps back and on */
	for (int i = 0; i < start_count; i++) {
		if (!is_in_box(&f, starts[i]) || !is_clear(&f, starts[i], f.apart * 0.9)) continue;
		int behind = trace(&f, starts[i], -1, back, most), n = 0;
		while (n < behind) line[n] = back[behind - 1 - n], n++;
		line[n++] = starts[i];
		n += trace(&f, starts[i], 1, &line[n], most);
		if (n < 5) continue;
		memcpy(laid[lines.n], (int[]){i, behind, n - behind - 1}, sizeof *laid);
		polys_add(m->arena, &lines, line, n);
		take(&f, line, n);
	}
	/* The lines are laid out on the land at rest, and drift only bends them. */
	f.noise = &moved;
	for (int i = 0; drift != 0 && i < lines.n; i++) {
		Vec start = starts[laid[i][0]];
		int behind = retrace(&f, start, -1, back, laid[i][1]), n = 0;
		while (n < behind) line[n] = back[behind - 1 - n], n++;
		line[n++] = start;
		n += retrace(&f, start, 1, &line[n], laid[i][2]);
		lines.v[i] = (Poly){arena_alloc(m->arena, (size_t)n * sizeof(Vec)), n};
		memcpy(lines.v[i].p, line, (size_t)n * sizeof(Vec));
	}
	Polys by_color[MOST_COLORS] = {{0}};
	for (int i = 0; i < lines.n; i++) {
		int color = (int)(rng_next(&rng) * marks);
		if (lines.v[i].n < 2) continue;
		Vec *spots = lines.v[i].p;
		int n = line_simplify(m->arena, spots, lines.v[i].n, f.step * 0.08);
		Path path = {0};
		for (int k = 0; k + 1 < n; k++) {
			Vec out, into;
			line_handles(spots, n, false, k, &out, &into);
			path_curve(m, &path, spots[k], out, into, spots[k + 1]);
		}
		path_add(m, &path, spots[n - 1]);
		polys_add(m->arena, &by_color[color], path.p, path.n);
	}
	add_backdrop(m);
	/* From nothing at each end to its width in the middle. */
	static const Vec TAPERED[] = {{0, 0}, {0.5, 1}, {1, 0}};
	for (int i = 0; i < marks; i++) {
		if (!by_color[i].n) continue;
		Item *line = add_lines(m, by_color[i], T_OPEN, own_line(p, mark_colors(p)[i]), p->line_width);
		if (p->variant == V_TAPERED) line->widths = TAPERED, line->width_count = 3;
	}
}
